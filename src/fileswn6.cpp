// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "mainwnd.h"
#include "usermenu.h"
#include "execute.h"
#include "plugins.h"
#include "fileswnd.h"
#include "dialogs.h"
#include "worker.h"
#include "cache.h"
#include "salheapstr.h" // feature 095
#include "salmaskname.h" // feature 141
#include "salcopyname.h" // feature 259
#include "pack.h"
#include "shellib.h"
#include "filesbox.h"
#include "zip.h"        // feature 108: CSalamanderDirectory::GetUpperDir
#include "salarcedit.h" // feature 108
#include "salbkgndcheck.h" // feature 372
#include "salstreamlist.h" // feature 526
#include "salexactpath.h"  // feature 542
#include "salanswer.h"     // feature 559

// helper variables for the dialogs in BuildScriptXXX()
BOOL ConfirmADSLossAll = FALSE;
BOOL ConfirmADSLossSkipAll = FALSE;
BOOL ConfirmCopyLinkContentAll = FALSE;
BOOL ConfirmCopyLinkContentSkipAll = FALSE;
BOOL ErrReadingADSIgnoreAll = FALSE;
BOOL ErrFileSkipAll = FALSE;
BOOL ErrTooLongNameSkipAll = FALSE;
BOOL ErrTooLongDirNameSkipAll = FALSE;
BOOL ErrTooLongTgtNameSkipAll = FALSE;
BOOL ErrTooLongTgtDirNameSkipAll = FALSE;
BOOL ErrTooLongSrcDirNameSkipAll = FALSE;
BOOL ErrListDirSkipAll = FALSE;
BOOL ErrTooBigFileFAT32SkipAll = FALSE;
BOOL ErrGetFileSizeOfLnkTgtIgnAll = FALSE;

//****************************************************************************
//
// Feature 107: a folder copied or moved onto ANOTHER PATH OF ITSELF
//
// The by-name checks of BuildScriptDir see only one spelling. Through an alias of the target
// (\\localhost\C$, \\127.0.0.1\C$, a mapped drive, a SUBST letter, a junction, the 8.3 or
// another-case spelling, a second WebDAV server name, another Unicode spelling on a folding
// server) a move of F "into the same place" merged F into itself and then deleted its empty
// folders (the files were refused by feature 103), and a move of F into itself or into one of
// its subfolders between two roots moved its content one level down and deleted the emptied
// folders. The file system's identity decides (salsamefile.h): the target folder T\name must not
// be F, and for a move neither T nor a folder above it may be F. The identities of T and of the
// folders above it are read once per operation (by the path as written and by the path it
// resolves to: a junction in the middle of the path), the source's once per selected folder,
// T\name only when it exists.

struct CDirTargetChain107
{
    char* Key;                          // the target folder the identities belong to (NULL = none read yet)
    TDirectArray<CSalFileIdentity> Ids; // T, its parent, ... up to the root (readable ones)
    TDirectArray<char*> Paths;          // the path each was read by (DupStr)
    BOOL Complete;                      // FALSE: low memory - the chain is not trusted

    CDirTargetChain107() : Ids(16, 16), Paths(16, 16)
    {
        Key = NULL;
        Complete = FALSE;
    }
    ~CDirTargetChain107() { Reset(); }
    void Reset()
    {
        if (Key != NULL)
            free(Key);
        Key = NULL;
        for (int i = 0; i < Paths.Count; i++)
            free(Paths[i]);
        Paths.DestroyMembers();
        if (!Paths.IsGood())
            Paths.ResetState();
        Ids.DestroyMembers();
        if (!Ids.IsGood())
            Ids.ResetState();
        Complete = FALSE;
    }
    BOOL AddPathAndParents(const char* path)
    {
        CSalHeapString up;
        if (!up.Copy(path))
            return FALSE;
        do
        {
            CSalFileIdentity id;
            if (SalGetFileIdentity(up.Get(), FALSE, &id, TRUE)) // through links: where the data lands
            {
                char* copy = DupStr(up.Get());
                if (copy == NULL)
                    return FALSE;
                Paths.Add(copy);
                if (!Paths.IsGood())
                {
                    Paths.ResetState();
                    free(copy);
                    return FALSE;
                }
                Ids.Add(id);
                if (!Ids.IsGood())
                {
                    Ids.ResetState();
                    return FALSE;
                }
            }
        } while (CutDirectory(up.Get()));
        return TRUE;
    }
    // the identities of 'targetDir' and of every folder above it (read on first use)
    void Ensure(const char* targetDir)
    {
        if (Key != NULL && strcmp(Key, targetDir) == 0)
            return;
        Reset();
        Key = DupStr(targetDir);
        if (Key == NULL)
            return;
        Complete = AddPathAndParents(targetDir);
        char* fin = SalGetFinalPathU8Alloc(targetDir); // a junction / symbolic link / SUBST resolved
        if (fin != NULL)
        {
            if (Complete && !SalPathEqualOrdinalCI(fin, targetDir))
                Complete = AddPathAndParents(fin);
            free(fin);
        }
    }
};

// The chain of the operation being built: a CDirChainScope107 in BuildScriptMain,
// BuildScriptMain2 and MoveFiles owns it (read anew for every operation, freed when that
// function returns); without a scope the chain is read for each folder.
static CDirTargetChain107* CurrentDirChain107 = NULL;

struct CDirChainScope107
{
    CDirTargetChain107 Chain;
    CDirTargetChain107* Prev;

    CDirChainScope107()
    {
        Prev = CurrentDirChain107;
        CurrentDirChain107 = &Chain;
    }
    ~CDirChainScope107() { CurrentDirChain107 = Prev; }
};

// feature 195: does the folder holding 'path' tell names apart by case (fsutil
// setCaseSensitiveInfo, a WSL folder)? FALSE when it does not or when it cannot be told (a
// network share, another file system) - the name rule stays then.
static BOOL ParentIsCaseSensitive(const char* path)
{
    CSalPathBuf dir;
    if (!dir.Set(path) || !dir.CutLastComponent())
        return FALSE;
    return SalDirIsCaseSensitive(dir.Get());
}

static int SalDirCaseQuery(const char* dir);

// feature 230 (from 195's ParentIsCaseSensitive): does the folder 'dir' tell names apart by case?
BOOL SalDirIsCaseSensitive(const char* dir)
{
    BOOL ret;
    if (CSalAnswering::Path<BOOL>(FALSE, &ret, dir, SalDirIsCaseSensitive)) // feature 559
        return ret;
    return SalDirCaseQuery(dir) == 1; // (review 17: without the volume check - the answer is the same)
}

// feature 454 (review 15): 1 = the folder 'dir' tells names apart by case, 0 = the file system says
// it does not, -1 = it cannot be told (another file system, a share, no access) - a caller that
// matches names without case only where that is safe takes -1 as case-sensitive
int SalDirCaseSensitivity(const char* dir)
{
    int r;
    if (CSalAnswering::Path<int>(-1, &r, dir, SalDirCaseSensitivity)) // feature 559
        return r;
    r = SalDirCaseQuery(dir);
    if (r >= 0)
        return r;
    // review 16: FAT and exFAT (USB sticks) do not answer the query, and they never tell names apart
    // by case - the volume of a drive-letter path says so; anything else (a share, a folder mounted
    // into another volume) stays "cannot be told"
    if (dir[0] != 0 && dir[1] == ':' && (dir[2] == '\\' || dir[2] == 0) &&
        ((dir[0] >= 'A' && dir[0] <= 'Z') || (dir[0] >= 'a' && dir[0] <= 'z')))
    {
        WCHAR root[4] = {(WCHAR)dir[0], L':', L'\\', 0};
        WCHAR fs[MAX_PATH + 1];
        if (GetVolumeInformationW(root, NULL, 0, NULL, NULL, NULL, fs, _countof(fs)) &&
            (_wcsicmp(fs, L"FAT") == 0 || _wcsicmp(fs, L"FAT32") == 0 || _wcsicmp(fs, L"exFAT") == 0))
            return 0;
    }
    return -1;
}

// the folder's own answer: 1 case-sensitive, 0 not, -1 the query is not answered
// feature 454 (review 19): the two paths name the same entry by the file system's identity (a link
// itself, not its target - review 20); an identity that cannot be read or told apart is "no" (rule 103)
BOOL SalPathsAreSameFile(const char* a, const char* b)
{
    CSalFileIdentity ia, ib;
    return SalGetFileIdentity(a, TRUE, &ia) && SalGetFileIdentity(b, TRUE, &ib) && SalFileIdMatch(ia, ib) == simEqual;
}

static int SalDirCaseQuery(const char* dir)
{
    HANDLE h = SalCreateFile(dir, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    // FILE_CASE_SENSITIVE_INFO / FileCaseSensitiveInfo (23) / FILE_CS_FLAG_CASE_SENSITIVE_DIR (1):
    // the SDK declares them only for Windows 10 1903 and later (_WIN32_WINNT is 0x0601 here)
    struct
    {
        ULONG Flags;
    } info = {0};
    BOOL ok = GetFileInformationByHandleEx(h, (FILE_INFO_BY_HANDLE_CLASS)23, &info, sizeof(info));
    HANDLES(CloseHandle(h));
    if (!ok)
        return -1;
    return (info.Flags & 0x00000001) != 0 ? 1 : 0;
}

// feature 195: a copy whose target is the source's name in another case ("a.txt" -> "A.txt",
// SalNameEqualOrdinalCI) goes to ANOTHER name in a folder that tells names apart by case: TRUE
// when the target does not exist (a case-insensitive folder finds the source under it; the
// worker creates the target with CREATE_NEW and decides by identity if it exists after all), or,
// in a folder that says it is case-sensitive, when the file system's identity read through links
// (as the copy reads) proves it another file. Anything else - a target that is the source (a
// hard link, a link to it), one that cannot be told apart, an existing target in a folder that
// does not say so (review: some mounts derive file ids from the path, so two spellings of one
// file differ by id) - gives FALSE: the copy is refused "to itself" as before.
static BOOL CopyTargetIsAnotherName(const char* source, const char* target)
{
    if (strcmp(source, target) == 0)
        return FALSE; // the very name
    if (SalGetFileAttributes(target) == INVALID_FILE_ATTRIBUTES)
    {
        DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
    }
    if (!ParentIsCaseSensitive(target))
        return FALSE;
    CSalFileIdentity srcId, tgtId;
    if (!SalGetFileIdentity(source, FALSE, &srcId) || !SalGetFileIdentity(target, FALSE, &tgtId))
        return FALSE;
    return SalFileIdMatch(srcId, tgtId) == simDifferent;
}

// 'sourceDir' (the folder being copied/moved), 'targetDir' (T, the folder it goes into),
// 'targetFull' (T\name). Returns the message to refuse with, or 0 to go on.
static int DirTargetIsSource107(CActionType type, const char* sourceDir, DWORD sourceDirAttr,
                                const char* targetDir, const char* targetFull, BOOL targetExists)
{
    CALL_STACK_MESSAGE5("DirTargetIsSource107(%d, %s, 0x%X, %s, , )", type, sourceDir, sourceDirAttr, targetDir);
    BOOL move = type == atMove;
    BOOL isLink = (sourceDirAttr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    // feature 155: a folder's own texts - a copy said "Cannot copy a file to itself."
    int refuse = move ? IDS_CANNOTMOVEDIRTOITSELF : IDS_CANNOTCOPYDIRTOITSELF;
    // 1. T\name exists and is the source: the copy/move would merge the folder into itself (a
    //    link is compared as the link itself - moving it "onto itself" deleted the link)
    if (targetExists)
    {
        CSalFileIdentity src, tgt;
        SalGetFileIdentity(sourceDir, isLink, &src, TRUE);
        SalGetFileIdentity(targetFull, isLink, &tgt, TRUE);
        BOOL paths = SalFileIdMatch(src, tgt) != simUnknown || SalPathsBelowServerLooselyEqualU8(sourceDir, targetFull);
        if (SalDirIsSame(src, tgt, move /* a move deletes the source tree: unreadable = refuse */, paths))
            return refuse;
    }
    // 2. a move of a folder INTO itself or into one of its subfolders (a link moves as the link,
    //    its content is only copied - a snapshot, as a copy into itself is)
    if (move && !isLink)
    {
        CSalFileIdentity src;
        if (SalGetFileIdentity(sourceDir, FALSE, &src, TRUE))
        {
            CDirTargetChain107 local;
            CDirTargetChain107* chain = CurrentDirChain107 != NULL ? CurrentDirChain107 : &local;
            chain->Ensure(targetDir);
            if (!chain->Complete)
                return refuse; // low memory: the move is not risked (the reason is not known)
            int n = chain->Ids.Count;
            for (int i = 0; i < n; i++)
            {
                const CSalFileIdentity& e = chain->Ids[i];
                BOOL paths = SalFileIdMatch(src, e) != simUnknown || SalPathsBelowServerLooselyEqualU8(sourceDir, chain->Paths[i]);
                if (SalDirIsSame(src, e, FALSE, paths))
                    return IDS_CANNOTMOVEDIRINTOITSELF; // feature 155: it said "to itself"
            }
        }
    }
    return 0;
}

//
// ****************************************************************************
// CFilesWindow
//

// helper variables for tests attempting to interrupt script building
DWORD LastTickCount;

void CFilesWindow::Activate(BOOL shares)
{
    CALL_STACK_MESSAGE_NONE
    //  TRACE_I("CFilesWindow::Activate");
    LastInactiveRefreshStart = LastInactiveRefreshEnd; // activation cancels information about the last refresh in the inactive window
    BOOL needToRefreshIcons = InactWinOptimizedReading;
    if (Is(ptDisk) || Is(ptZIPArchive)) // disks and archives
    {
        if (!SkipOneActivateRefresh && (!GetNetworkDrive() || !Configuration.DrvSpecRemoteDoNotRefreshOnAct) ||
            InactiveRefreshTimerSet) // delayed refresh in an inactive window must be performed immediately upon activation
        {
            // feature 372: a network folder (a WSL folder above all) is checked in the background -
            // the synchronous CheckPath below made the activation wait for the network (a stopped
            // WSL distribution answers after ~2 s); the result posts the same refreshes as the code
            // below (OnBkgndPathCheckDone), for a network folder always the refresh
            if (SalBkgndCheckRoute(TRUE, GetNetworkDrive()) && RequestBkgndPathCheck(SAL_BKCHK_ACTIVATE))
            {
                if (InactiveRefreshTimerSet) // the refresh that follows the check covers it
                {
                    KillTimer(HWindow, IDT_INACTIVEREFRESH);
                    InactiveRefreshTimerSet = FALSE;
                }
                needToRefreshIcons = FALSE; // the refresh reads the icons again
                goto ACTIVATE_ICONS;
            }

            DWORD checkPathRet;
            if ((checkPathRet = CheckPath(FALSE)) != ERROR_SUCCESS)
            {
                if (checkPathRet == ERROR_USER_TERMINATED) // user pressed ESC -> switch to fixed drive
                {
                    if (MainWindow->LeftPanel == this)
                    {
                        if (!ChangeLeftPanelToFixedWhenIdleInProgress)
                            ChangeLeftPanelToFixedWhenIdle = TRUE;
                    }
                    else
                    {
                        if (!ChangeRightPanelToFixedWhenIdleInProgress)
                            ChangeRightPanelToFixedWhenIdle = TRUE;
                    }
                }
                else // another path error, schedule a refresh
                {
                    HANDLES(EnterCriticalSection(&TimeCounterSection));
                    int t1 = MyTimeCounter++;
                    HANDLES(LeaveCriticalSection(&TimeCounterSection));
                    PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
                }
                needToRefreshIcons = FALSE;
            }
            else // path appears to be OK
            {
                if (!AutomaticRefresh && !GetNetworkDrive() ||           // manual disk refresh (excluding network drives)
                    GetNetworkDrive() &&                                 // for network drives, we refresh on every
                        !Configuration.DrvSpecRemoteDoNotRefreshOnAct || // activation unless explicitly disabled (used to handle Samba behavior)
                    shares && !GetNetworkDrive() ||                      // restore shares (not relevant for network drives)
                    InactiveRefreshTimerSet)                             // delayed refresh in inactive window must be executed immediately upon activation
                {
                    if (InactiveRefreshTimerSet)
                    {
                        //            TRACE_I("Refreshing on window activation (refresh in inactive window was delayed)");
                        KillTimer(HWindow, IDT_INACTIVEREFRESH);
                        InactiveRefreshTimerSet = FALSE;
                    }
                    HANDLES(EnterCriticalSection(&TimeCounterSection));
                    int t1 = MyTimeCounter++;
                    HANDLES(LeaveCriticalSection(&TimeCounterSection));
                    PostMessage(HWindow, WM_USER_REFRESH_DIR_EX, FALSE, t1); // we know this is probably an unnecessary refresh
                    needToRefreshIcons = FALSE;
                }
                else // on automatically refreshed drives update at least disk-free-space
                {
                    RefreshDiskFreeSpace(FALSE, TRUE);
                }
            }
        }
    }
    else
    {
        if (Is(ptPluginFS)) // plug-in FS: send FSE_ACTIVATEREFRESH so the plug-in can refresh itself
        {
            if (!SkipOneActivateRefresh)
                PostMessage(HWindow, WM_USER_REFRESH_PLUGINFS, 0, 0);
        }
    }

ACTIVATE_ICONS:

    if (needToRefreshIcons)
    {
        //    TRACE_I("Refreshing icons/thumbnails/icon-overlays (we have read only visible ones)");
        SleepIconCacheThread();
        InactWinOptimizedReading = FALSE;
        WakeupIconCacheThread();
    }
}

// feature 372: the background path check of the panel (contracts/background-path-check.md)
BOOL CFilesWindow::RequestBkgndPathCheck(int purpose)
{
    CALL_STACK_MESSAGE2("CFilesWindow::RequestBkgndPathCheck(%d)", purpose);
    if (BkgndCheckRunning)
    {
        // at most one worker per panel: its result serves this request too - unless it checks
        // another folder or hangs (a dead network redirector): then it is abandoned (its late
        // result is dropped by the generation number) and a new worker checks the current folder
        BOOL samePath = BkgndCheckPath != NULL && SalPathEqualOrdinalCI(BkgndCheckPath, GetPath());
        if (!SalBkgndCheckAbandon(GetTickCount() - BkgndCheckStartTime, samePath))
        {
            BkgndCheckWanted |= purpose;
            return TRUE;
        }
        TRACE_I("RequestBkgndPathCheck: the running check is abandoned (another folder or no answer)");
    }
    char* path = _strdup(GetPath()); // the whole path (long paths), never cut
    if (path == NULL)
        return FALSE;
    if (!StartBkgndPathCheck(HWindow, GetPath(), (int)GetPanelType(), BkgndCheckGen + 1))
    {
        free(path);
        return FALSE;
    }
    BkgndCheckGen++;
    free(BkgndCheckPath);
    BkgndCheckPath = path;
    BkgndCheckStartTime = GetTickCount();
    if (!BkgndCheckRunning) // an abandoned worker's requests carry over to the new one
        BkgndCheckWanted = 0;
    BkgndCheckRunning = TRUE;
    BkgndCheckWanted |= purpose;
    return TRUE;
}

void CFilesWindow::OnBkgndPathCheckDone(CBkgndPathCheckData* data)
{
    CALL_STACK_MESSAGE1("CFilesWindow::OnBkgndPathCheckDone()");
    if (!BkgndCheckRunning || data->Gen != BkgndCheckGen)
    { // the result of an abandoned worker: a newer one checks the panel's current folder
        delete data;
        return;
    }
    BkgndCheckRunning = FALSE;
    free(BkgndCheckPath);
    BkgndCheckPath = NULL;
    int wanted = BkgndCheckWanted;
    BkgndCheckWanted = 0;
    // the result describes the folder it was taken for: only while the panel still shows it
    BOOL diskOrArchive = Is(ptDisk) || Is(ptZIPArchive);
    BOOL samePath = diskOrArchive && data->PanelType == (int)GetPanelType() &&
                    SalPathEqualOrdinalCI(data->Path, GetPath());
    switch (SalBkgndCheckAction(wanted, samePath, data->Valid))
    {
    case sbcaRefreshEx: // the activation's refresh, as the synchronous code posted it
    {
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR_EX, FALSE, t1); // we know this is probably an unnecessary refresh
        break;
    }

    case sbcaRefresh: // not accessible: the refresh shows the error and leaves the folder (as before)
    {
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
        break;
    }

    case sbcaRestart: // the panel shows another folder now; a request may have come for it
    {
        if (diskOrArchive)
            RequestBkgndPathCheck(wanted);
        break;
    }

    default:
        break;
    }
    delete data;
}

void CFilesWindow::StartAutoRefreshVerify()
{
    CALL_STACK_MESSAGE_NONE
    KillTimer(HWindow, IDT_AUTOREFRESHVERIFY); // a newer refresh starts the 400 ms again
    AutoRefreshVerifyTimerSet = SetTimer(HWindow, IDT_AUTOREFRESHVERIFY, 400, NULL) != 0;
    if (!AutoRefreshVerifyTimerSet)
        TRACE_E("CFilesWindow::StartAutoRefreshVerify(): SetTimer failed");
}

BOOL CFilesWindow::MakeFileList(HANDLE hFile)
{
    CALL_STACK_MESSAGE_NONE
    BOOL ret = TRUE;

    if (FilesActionInProgress)
        return FALSE;

    // feature 525: one line of the list - it holds $(Path) and $(FullName) whole (it was 1000 bytes)
    CSalHeapArray<char, 3 * SAL_MAX_PATH_UTF8> line;
    if (line == NULL)
    {
        TRACE_E(LOW_MEMORY);
        SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }

    FilesActionInProgress = TRUE;

    int focusIndex = 0;
    int alloc;
    int count = GetSelCount();
    if (count == 0)
    {
        focusIndex = GetCaretIndex();
        alloc = 1;
    }
    else
        alloc = count;

    int* indexes;
    indexes = new int[alloc];
    if (indexes == NULL)
    {
        TRACE_E(LOW_MEMORY);
        FilesActionInProgress = FALSE;
        return FALSE;
    }
    else
    {
        if (count > 0)
            GetSelItems(count, indexes);
        else
            indexes[0] = focusIndex;

        int files = 0;
        int dirs = 0;
        CFileData* f;

        // in the first phase, compute maximum width of variables (if some use $(name:max))
        int maxSizes[100];
        int maxSizesCount = 100;
        ZeroMemory(maxSizes, sizeof(maxSizes));
        int i;
        for (i = 0; i < alloc; i++)
        {
            if (indexes[i] >= 0 && indexes[i] < Dirs->Count + Files->Count)
            {
                f = (indexes[i] < Dirs->Count) ? &Dirs->At(indexes[i]) : &Files->At(indexes[i] - Dirs->Count);

                if (!ExpandMakeFileList(HWindow, Configuration.FileListHistory[0], &PluginData, f,
                                        indexes[i] < Dirs->Count, NULL, 0, TRUE, maxSizes, maxSizesCount,
                                        ValidFileData, GetPath(), i != 0))
                {
                    ret = FALSE;
                    goto exitus;
                }
            }
        }
        // in the second phase, apply these widths
        for (i = 0; i < alloc; i++)
        {
            if (indexes[i] >= 0 && indexes[i] < Dirs->Count + Files->Count)
            {
                f = (indexes[i] < Dirs->Count) ? &Dirs->At(indexes[i]) : &Files->At(indexes[i] - Dirs->Count);

                *line.Get() = 0;
                if (ExpandMakeFileList(HWindow, Configuration.FileListHistory[0], &PluginData, f,
                                       indexes[i] < Dirs->Count, line, line.Size(), FALSE, maxSizes, maxSizesCount,
                                       ValidFileData, GetPath(), TRUE))
                {
                    DWORD len = (DWORD)strlen(line);
                    if (len > 0)
                    {
                        DWORD written;
                        if (!WriteFile(hFile, line, len, &written, NULL) || written != len)
                        {
                            DWORD err = GetLastError();
                            SalMessageBox(HWindow, GetErrorText(err),
                                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                            ret = FALSE;
                            goto exitus;
                        }
                    }
                }
                else
                {
                    ret = FALSE;
                    goto exitus;
                }
            }
        }
    exitus:
        delete[] (indexes);
    }
    FilesActionInProgress = FALSE;
    return ret;
}

DWORD GetPathFlagsForCopyOp(const char* path, DWORD netFlag, DWORD fixedFlag)
{
    if (IsUNCPath(path))
        return netFlag;
    else
    {
        UINT drvType = MyGetDriveType(path);
        if (drvType == DRIVE_REMOTE)
            return netFlag;
        else if (drvType == DRIVE_FIXED || drvType == DRIVE_RAMDISK || drvType == DRIVE_CDROM)
            return fixedFlag;
        else if (drvType == DRIVE_REMOVABLE && UpperCase[path[0]] >= 'A' && UpperCase[path[0]] <= 'Z' && path[1] == ':' &&
                 GetDriveFormFactor(UpperCase[path[0]] - 'A' + 1) == 0 /* not a floppy */)
        {
            return fixedFlag; // removable but not a floppy, e.g. USB stick or a camera via USB (e.g. FZ45) - we treat them as fixed, they're fast enough
        }
    }
    return 0;
}

BOOL CFilesWindow::MoveFiles(const char* source, const char* target, const char* remapNameFrom,
                             const char* remapNameTo, HANDLE* mover)
{
    CALL_STACK_MESSAGE5("CFilesWindow::MoveFiles(%s, %s, %s, %s)",
                        source, target, remapNameFrom, remapNameTo);
    if (!FilesActionInProgress)
    {
        // whole-path buffers (BuildScriptDir appends to both in place); +4 reserve for "\\*"
        CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 4> sourceDir;
        CSalMaxPathBuffer targetDir;
        if (sourceDir.Get() == NULL || targetDir.Get() == NULL)
        {
            TRACE_E(LOW_MEMORY);
            return FALSE;
        }

        if (CheckPath(TRUE, source) != ERROR_SUCCESS)
            return FALSE;

        FilesActionInProgress = TRUE;

        ConfirmADSLossAll = FALSE;
        ConfirmADSLossSkipAll = FALSE;
        ConfirmCopyLinkContentAll = FALSE;
        ConfirmCopyLinkContentSkipAll = FALSE;
        ErrReadingADSIgnoreAll = FALSE;
        ErrFileSkipAll = FALSE;
        ErrTooLongNameSkipAll = FALSE;
        ErrTooLongDirNameSkipAll = FALSE;
        ErrTooLongTgtNameSkipAll = FALSE;
        ErrTooLongTgtDirNameSkipAll = FALSE;
        ErrTooLongSrcDirNameSkipAll = FALSE;
        ErrListDirSkipAll = FALSE;
        ErrTooBigFileFAT32SkipAll = FALSE;
        ErrGetFileSizeOfLnkTgtIgnAll = FALSE;
        CDirChainScope107 dirChainScope107; // feature 107: the target's identities, read once for this operation

        //---  create the script object
        COperations* script = new COperations(100, 50, NULL, NULL, NULL);
        if (script == NULL)
        {
            TRACE_E(LOW_MEMORY);
            FilesActionInProgress = FALSE;
            SetCurrentDirectoryToSystem();
            return FALSE;
        }
        script->RemapNameFrom = remapNameFrom;
        script->RemapNameFromLen = (int)strlen(remapNameFrom);
        script->RemapNameTo = remapNameTo;
        script->RemapNameToLen = (int)strlen(remapNameTo);

        BOOL sameRootPath = HasTheSameRootPath(source, target);
        script->SameRootButDiffVolume = sameRootPath && !HasTheSameRootPathAndVolume(source, target);
        script->ShowStatus = !sameRootPath || script->SameRootButDiffVolume;
        script->IsCopyOperation = FALSE;
        // script->IsCopyOrMoveOperation = TRUE;   // commented out because we don't want to add this Move to the Copy/Move operation queue

        BOOL fastDirectoryMove = TRUE;          // Configuration.FastDirectoryMove;
        if (fastDirectoryMove &&                // fast-dir-move is not globally disabled
            HasTheSameRootPath(source, target)) // + within the same drive
        {
            UINT sourceType = DRIVE_REMOTE;
            if (source[0] != '\\') // not a UNC path (that is always "remote")
            {
                char root[4] = " :\\";
                root[0] = source[0];
                sourceType = SalGetDriveTypeU8(root);
            }

            if (sourceType == DRIVE_REMOTE) // network drive
            {                               // detect Novell disks - fast-directory-move doesn't work on them
                if (IsNOVELLDrive(source))
                    fastDirectoryMove = Configuration.NetwareFastDirMove;
            }
        }

        //---  initialize build interruption test
        LastTickCount = GetTickCount();

        //---  enumerate files/directories of the source directory

        int len = (int)strlen(source);
        if (source[len - 1] == '\\')
            len--;
        memcpy(sourceDir, source, len);
        sourceDir[len++] = '\\';
        strcpy(sourceDir + len, "*");

        WIN32_FIND_DATAW fileW;
        HANDLE find = SalFindFirstFile(sourceDir, &fileW);
        if (find == INVALID_HANDLE_VALUE)
        {
            FreeScript(script);
            FilesActionInProgress = FALSE;
            SetCurrentDirectoryToSystem();
            return FALSE;
        }
        else
        {
            sourceDir[len] = 0;

            CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
            HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

            GetAsyncKeyState(VK_ESCAPE); // initialize GetAsyncKeyState - see help


            strcpy(targetDir, target);

            BOOL sourceSupADS = IsPathOnVolumeSupADS(sourceDir, NULL);
            BOOL targetIsFAT32 /*, targetSupEFS*/;
            BOOL targetSupADS = IsPathOnVolumeSupADS(targetDir, &targetIsFAT32);
            CTargetPathState targetPathState = GetTargetPathState(tpsUnknown, targetDir);
            DWORD srcAndTgtPathsFlags = GetPathFlagsForCopyOp(sourceDir, OPFL_SRCPATH_IS_NET, OPFL_SRCPATH_IS_FAST) |
                                        GetPathFlagsForCopyOp(targetDir, OPFL_TGTPATH_IS_NET, OPFL_TGTPATH_IS_FAST);
            script->SourcePathIsNetwork = (srcAndTgtPathsFlags & OPFL_SRCPATH_IS_NET) != 0;

            script->TargetPathSupADS = targetSupADS;
            //      script->TargetPathSupEFS = targetSupEFS;

            DWORD d1, d2, d3, d4;
            if (MyGetDiskFreeSpace(targetDir, &d1, &d2, &d3, &d4))
            {
                script->BytesPerCluster = d1 * d2;
                // W2K and later: the product d1 * d2 * d3 didn't work on DFS trees, reported by Ludek.Vydra@k2atmitec.cz
                script->FreeSpace = MyGetDiskFreeSpace(targetDir);
            }

            BOOL scriptOK = TRUE;          // result of script creation, success?
            WIN32_FIND_DATA file;          // legacy-shaped view (attributes/times/sizes, no names)
            char nameU8[SAL_FIND_NAME_U8]; // UTF-8 of cFileName
            do
            {
                SalConvertFindDataW(&fileW, &file, nameU8, sizeof(nameU8), NULL, 0);
                if (nameU8[0] != 0 &&
                    (nameU8[0] != '.' ||
                     (nameU8[1] != 0 && (nameU8[1] != '.' || nameU8[2] != 0))))
                {
                    if (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    {
                        if (!BuildScriptDir(script, atMove, sourceDir, sourceSupADS, targetDir,
                                            targetPathState, targetSupADS, targetIsFAT32, NULL,
                                            nameU8, NULL, NULL, NULL, file.dwFileAttributes, NULL,
                                            TRUE, FALSE, fastDirectoryMove, NULL, NULL, &file.ftLastWriteTime,
                                            srcAndTgtPathsFlags))
                        {
                            scriptOK = FALSE;
                            break;
                        }
                    }
                    else
                    {
                        if (!BuildScriptFile(script, atMove, sourceDir, sourceSupADS, targetDir,
                                             targetPathState, targetSupADS, targetIsFAT32, NULL,
                                             nameU8, NULL,
                                             CQuadWord(file.nFileSizeLow, file.nFileSizeHigh),
                                             NULL, NULL, file.dwFileAttributes, NULL, FALSE, NULL,
                                             srcAndTgtPathsFlags))
                        {
                            scriptOK = FALSE;
                            break;
                        }
                    }
                }
            } while (SalFindNextFile(find, &fileW));
            SalFindClose(find);
            const BOOL givenUp = CSalAnswering::IsGivenUp(); // feature 559: the list is not whole
            if (givenUp)
                scriptOK = FALSE;
            int i;
            for (i = 0; i < script->Count; i++)
                script->TotalSize += script->At(i).Size;
            SetCursor(oldCur);
            DestroySafeWaitWindow();
            // script built, let it execute
            CSalAnswering::CDirect direct; // the worker makes the calls
            if (script->Count != 0)
            {
                CProgressDialog dlg(HWindow, script, LoadStrU8(IDS_UNPACKTMPMOVE), NULL, NULL, FALSE, NULL);
                dlg.SetMayLeaveWorker(mover);
                int res = 0;
                if (!scriptOK || (res = (int)dlg.Execute()) == IDABORT || res == 0 || res == -1)
                {
                    UpdateWindow(MainWindow->HWindow);
                    if (!script->IsGood())
                        script->ResetState();
                    FreeScript(script);
                    FilesActionInProgress = FALSE;
                    SetCurrentDirectoryToSystem();
                    return FALSE;
                }
                else
                    UpdateWindow(MainWindow->HWindow);
            }
            else
            {
                FreeScript(script);
                UpdateWindow(MainWindow->HWindow);
            }
            FilesActionInProgress = FALSE;
            SetCurrentDirectoryToSystem();
            return !givenUp;
        }
    }
    return FALSE;
}

BOOL ContainsString(TIndirectArray<char>* usedNames, const char* name, int* index)
{
    CALL_STACK_MESSAGE_NONE
    if (usedNames != NULL)
    {
        if (usedNames->Count == 0)
        {
            if (index != NULL)
                *index = 0;
            return FALSE;
        }

        int l = 0, r = usedNames->Count - 1, m;
        while (1)
        {
            m = (l + r) / 2;
            char* hw = usedNames->At(m);
            int res = SalNameCompareOrdinalCI(hw, -1, name, -1); // feature 092: as SortNames (fileswna.cpp sorts with it)
            if (res == 0)                                        // found
            {
                if (index != NULL)
                    *index = m;
                return TRUE;
            }
            else
            {
                if (res > 0)
                {
                    if (l == r || l > m - 1) // not found
                    {
                        if (index != NULL)
                            *index = m; // should be at this position
                        return FALSE;
                    }
                    r = m - 1;
                }
                else
                {
                    if (l == r) // not found
                    {
                        if (index != NULL)
                            *index = m + 1; // should be right after this position
                        return FALSE;
                    }
                    l = m + 1;
                }
            }
        }
    }
    return FALSE;
}

void AddStringToNames(TIndirectArray<char>* usedNames, const char* txt)
{
    CALL_STACK_MESSAGE_NONE
    char* str = DupStr(txt);
    if (str != NULL)
    {
        int index;
        if (ContainsString(usedNames, str, &index))
        {
            TRACE_E("Unexpected situation in AddStringToNames().");
            free(str);
        }
        else
        {
            usedNames->Insert(index, str);
            if (!usedNames->IsGood())
            {
                free(str);
                usedNames->ResetState();
            }
        }
    }
}

BOOL CFilesWindow::BuildScriptMain2(COperations* script, BOOL copy, char* targetDir,
                                    CCopyMoveData* data)
{
    CALL_STACK_MESSAGE3("CFilesWindow::BuildScriptMain2(, %d, %s, )", copy, targetDir);
    if (!script->IsGood())
        return FALSE;
    script->CompressedSize = CQuadWord(0, 0);
    script->ClearReadonlyMask = 0xFFFFFFFF;
    script->TotalSize = CQuadWord(0, 0);
    script->OccupiedSpace = CQuadWord(0, 0);
    script->TotalFileSize = CQuadWord(0, 0);

    ConfirmADSLossAll = FALSE;
    ConfirmADSLossSkipAll = FALSE;
    ConfirmCopyLinkContentAll = FALSE;
    ConfirmCopyLinkContentSkipAll = FALSE;
    ErrReadingADSIgnoreAll = FALSE;
    ErrFileSkipAll = FALSE;
    ErrTooLongNameSkipAll = FALSE;
    ErrTooLongDirNameSkipAll = FALSE;
    ErrTooLongTgtNameSkipAll = FALSE;
    ErrTooLongTgtDirNameSkipAll = FALSE;
    ErrTooLongSrcDirNameSkipAll = FALSE;
    ErrListDirSkipAll = FALSE;
    ErrTooBigFileFAT32SkipAll = FALSE;
    ErrGetFileSizeOfLnkTgtIgnAll = FALSE;
    CDirChainScope107 dirChainScope107; // feature 107: the target's identities, read once for this operation

    char root[SAL_ROOT_PATH_SIZE];
    char fsName[MAX_PATH];
    DWORD dummy, flags;

    //---  initialize the build interruption test
    LastTickCount = GetTickCount();

    BOOL fastDirectoryMove = TRUE; // Configuration.FastDirectoryMove;
    if (data->Count > 0)
    {
        char* name = data->At(0)->FileName;
        UINT sourceType = DRIVE_REMOTE;
        if (name != NULL && LowerCase[*name] >= 'a' && LowerCase[*name] <= 'z' &&
            *(name + 1) == ':') // not a UNC path (UNC paths are always "remote")
        {
            sourceType = MyGetDriveType(name);
        }
        if (name != NULL)
        {
            if (sourceType == DRIVE_REMOTE || sourceType == DRIVE_REMOVABLE)
            {
                GetRootPath(root, name, _countof(root));
                SalSetCurrentDirectoryU8(root);
            }
            else
                SalSetCurrentDirectoryU8(targetDir);

            if (fastDirectoryMove &&                   // fast-dir-move is not globally disabled
                !copy && sourceType == DRIVE_REMOTE && // + move operation + network disk
                HasTheSameRootPath(name, targetDir))   // + within one drive
            {                                          // detect Novell disks - fast-directory-move doesn't work on them
                if (IsNOVELLDrive(name))
                    fastDirectoryMove = Configuration.NetwareFastDirMove;
            }

            if (sourceType == DRIVE_REMOVABLE)
                script->RemovableSrcDisk = TRUE;

            if (Configuration.ClearReadOnly)
            {
                if (sourceType == DRIVE_REMOTE)
                {
                    GetRootPath(root, name, _countof(root));
                    fsName[0] = 0;
                    if (SalGetVolumeInformationU8(root, NULL, 0, NULL, &dummy, &flags, fsName, MAX_PATH) &&
                        StrICmp(fsName, "CDFS") == 0)
                    {
                        script->ClearReadonlyMask = ~(FILE_ATTRIBUTE_READONLY);
                    }
                }
                else
                {
                    if (sourceType == DRIVE_CDROM)
                        script->ClearReadonlyMask = ~(FILE_ATTRIBUTE_READONLY);
                }
            }
        }
    }

    // check if the target is a removable medium (floppy, ZIP) -> larger buffer is used for speed
    if (LowerCase[*targetDir] >= 'a' && LowerCase[*targetDir] <= 'z' &&
        *(targetDir + 1) == ':')
    {
        char root2[4] = " :\\";
        root2[0] = targetDir[0];
        UINT targetType = SalGetDriveTypeU8(root2);

        if (targetType == DRIVE_REMOVABLE)
            script->RemovableTgtDisk = TRUE;
    }

    CActionType type = (copy ? atCopy : atMove);
    // feature 012: clipboard/drag source and target full paths may exceed
    // MAX_PATH; these buffers are heap-backed SAL_MAX_PATH_UTF8 (this top-level
    // paste builder holds four of them at once, too large for the stack) and
    // released on every return by the holder's destructor
    struct CPasteBufs
    {
        char *SourcePath, *LastSourcePath, *TargetPath, *MapNameBuf;
        CPasteBufs()
        {
            SourcePath = (char*)malloc(SAL_MAX_PATH_UTF8);
            LastSourcePath = (char*)malloc(SAL_MAX_PATH_UTF8);
            TargetPath = (char*)malloc(SAL_MAX_PATH_UTF8);
            MapNameBuf = (char*)malloc(SAL_MAX_PATH_UTF8);
        }
        ~CPasteBufs()
        {
            if (SourcePath != NULL)
                free(SourcePath);
            if (LastSourcePath != NULL)
                free(LastSourcePath);
            if (TargetPath != NULL)
                free(TargetPath);
            if (MapNameBuf != NULL)
                free(MapNameBuf);
        }
        BOOL IsGood() { return SourcePath != NULL && LastSourcePath != NULL && TargetPath != NULL && MapNameBuf != NULL; }
    } pasteBufs;
    if (!pasteBufs.IsGood())
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    char* sourcePath = pasteBufs.SourcePath;
    char* lastSourcePath = pasteBufs.LastSourcePath;
    char* targetPath = pasteBufs.TargetPath;
    char* mapNameBuf = pasteBufs.MapNameBuf;
    lastSourcePath[0] = 0;
    BOOL sourceSupADS = FALSE;
    strcpy(targetPath, targetDir);
    SalPathAddBackslash(targetPath, SAL_MAX_PATH_UTF8);
    BOOL targetIsFAT32 /*, targetSupEFS*/;
    BOOL targetSupADS = IsPathOnVolumeSupADS(targetPath, &targetIsFAT32);
    script->TargetPathSupADS = targetSupADS;
    DWORD srcAndTgtPathsFlags = GetPathFlagsForCopyOp(targetPath, OPFL_TGTPATH_IS_NET, OPFL_TGTPATH_IS_FAST);
    //  script->TargetPathSupEFS = targetSupEFS;
    CTargetPathState targetPathState = GetTargetPathState(tpsUnknown, targetPath);
    char* targetName = targetPath + strlen(targetPath);
    BOOL makeCopyOfName = data->MakeCopyOfName;
    TIndirectArray<char>* usedNames = NULL; // list of all newly created names (used when makeCopyOfName==TRUE)
    if (makeCopyOfName)
        usedNames = new TIndirectArray<char>(100, 50);

    DWORD d1, d2, d3, d4;
    if (MyGetDiskFreeSpace(targetPath, &d1, &d2, &d3, &d4))
    {
        script->BytesPerCluster = d1 * d2;
        // W2K and later: the product d1 * d2 * d3 did not work on DFS trees, reported by Ludek.Vydra@k2atmitec.cz
        script->FreeSpace = MyGetDiskFreeSpace(targetPath);
    }

    int i;
    for (i = 0; i < data->Count; i++)
    {
        char* fileName = data->At(i)->FileName;
        char* mapName = data->At(i)->MapName;

        DWORD attrs = SalGetFileAttributes(fileName);
        if (attrs != 0xFFFFFFFF)
        {
            char* s = fileName + strlen(fileName);
            while (--s >= fileName && *s != '\\')
                ;
            if (s > fileName)
            {
                memcpy(sourcePath, fileName, s - fileName);
                sourcePath[s - fileName] = 0;
                if (StrICmp(lastSourcePath, sourcePath) != 0)
                {
                    memcpy(lastSourcePath, fileName, s - fileName + 1);
                    lastSourcePath[s - fileName + 1] = 0;
                    sourceSupADS = IsPathOnVolumeSupADS(lastSourcePath, NULL);
                    srcAndTgtPathsFlags &= ~(OPFL_SRCPATH_IS_NET | OPFL_SRCPATH_IS_FAST);
                    srcAndTgtPathsFlags |= GetPathFlagsForCopyOp(lastSourcePath, OPFL_SRCPATH_IS_NET, OPFL_SRCPATH_IS_FAST);
                    lastSourcePath[s - fileName] = 0;
                }
                if (SalPathEqualOrdinalCI(sourcePath, targetPath) && // "Copy of..." is done only if paths match
                    makeCopyOfName)                                  // check if we will need a "Copy of..." name
                {
                    strcpy(targetName, s + 1); // copy the proposed full target name into targetPath
                    BOOL isKnown;
                    BOOL copyNameTooLong = FALSE; // feature 259: no copy name fits a file system - "too long", never "to itself"
                    // mapName must be NULL here, otherwise data->MakeCopyOfName could not be TRUE
                    if ((isKnown = ContainsString(usedNames, targetName)) != 0 ||
                        SalGetFileAttributes(targetPath) != 0xFFFFFFFF)
                    { // name already exists, we must generate a new one
                        if (!isKnown)
                            AddStringToNames(usedNames, targetName);
                        char copyTxt[100];
                        lstrcpyn(copyTxt, LoadStrU8(IDS_NEWNAME_COPY), 100); // UTF-8: the word becomes part of a file name (feature 127)
                        char ofTxt[100];
                        lstrcpyn(ofTxt, LoadStrU8(IDS_NEWNAME_OF), 100);
                        char copyOpenPar[100];
                        lstrcpyn(copyOpenPar, copyTxt, 98);
                        lstrcpyn(copyOpenPar + strlen(copyOpenPar), " (", 100 - (int)strlen(copyOpenPar));
                        char hyphenCopy[100];
                        strcpy(hyphenCopy, " - ");
                        lstrcpyn(hyphenCopy + strlen(hyphenCopy), copyTxt, 100 - (int)strlen(hyphenCopy));
                        char number[20];
                        int val = 0;
                        if (WindowsVistaAndLater)
                        {
                            // feature 259: "name - Copy.ext" and "name - Copy (++val).ext" are built whole by
                            // the rule of salcopyname.h; the candidate was assembled in a 260-byte window and
                            // dropped at 260 bytes - the copy then went to its source ("to itself")
                            char copyName[SAL_FIND_NAME_U8 + 200]; // any name a file system takes, with room to judge a longer one
                            while (1)
                            {
                                if (SalMakeCopyNameU8(s + 1, (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0, hyphenCopy, ++val,
                                                      copyName, sizeof(copyName)) != SAL_COPYNAME_OK ||
                                    (targetName - targetPath) + strlen(copyName) >= SAL_MAX_PATH_UTF8)
                                {
                                    copyNameTooLong = TRUE; // a later attempt is not shorter (see salcopyname.h)
                                    break;
                                }
                                strcpy(targetName, copyName);
                                if ((isKnown = ContainsString(usedNames, targetName)) != 0 ||
                                    SalGetFileAttributes(targetPath) != 0xFFFFFFFF)
                                {
                                    if (!isKnown)
                                        AddStringToNames(usedNames, targetName);
                                }
                                else
                                {
                                    strcpy(mapNameBuf, targetName);
                                    mapName = mapNameBuf;
                                    break;
                                }
                            }
                        }
                        else if ((targetName - targetPath) + MAX_PATH + 1 > SAL_MAX_PATH_UTF8 || strlen(s + 1) >= MAX_PATH)
                            copyNameTooLong = TRUE; // feature 259: the patterns below write up to MAX_PATH + 1 bytes at targetName
                        else
                        {
                            if (strncmp(s + 1, copyOpenPar, strlen(copyOpenPar)) == 0)
                            {
                                char* num = s + 1 + strlen(copyOpenPar);
                                while (*num >= '0' && *num <= '9')
                                    num++;
                                if (*num == ')')
                                {
                                    val = 1;

                                _NEXT_1: // pattern "copy (++val)*"

                                    lstrcpyn(targetName, copyOpenPar, MAX_PATH);
                                    sprintf(number, "%d)", ++val);
                                    lstrcpyn(targetName + strlen(targetName), number, (int)(MAX_PATH - strlen(targetName)));
                                    lstrcpyn(targetName + strlen(targetName), num + 1, (int)(1 + MAX_PATH - strlen(targetName))); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                    if (strlen(targetName) < MAX_PATH)                                                            // name assembly succeeded, otherwise we ignore the result
                                    {
                                        if ((isKnown = ContainsString(usedNames, targetName)) != 0 ||
                                            SalGetFileAttributes(targetPath) != 0xFFFFFFFF)
                                        {
                                            if (!isKnown)
                                                AddStringToNames(usedNames, targetName);
                                            goto _NEXT_1;
                                        }
                                        else
                                        {
                                            strcpy(mapNameBuf, targetName);
                                            mapName = mapNameBuf;
                                        }
                                    }
                                    else
                                        copyNameTooLong = TRUE; // feature 259 (was: the copy went to its source)
                                }
                                else
                                {
                                    val = 1;
                                    int len = (int)strlen(targetName);
                                    char* ext = strrchr(num, '.');
                                    char* num2 = ext == NULL ? (s + 1 + len - 1) : (ext - 1);
                                    if (num2 > s && *num2 == ')')
                                    {
                                        while (--num2 > s && *num2 >= '0' && *num2 <= '9')
                                            ;
                                        if (num2 > s && *num2 == '(')
                                        {
                                            if (num2 - 1 > s && *(num2 - 1) == ' ')
                                                num2--;
                                        }
                                        else
                                            num2 = NULL;
                                    }
                                    else
                                        num2 = NULL;

                                _NEXT_2: // typ "* (++val)"

                                    sprintf(number, " (%d)", ++val);
                                    if (ext == NULL)
                                    {
                                        if (num2 == NULL)
                                            lstrcpyn(targetName + len, number, 1 + MAX_PATH - len); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                        else
                                            lstrcpyn(targetName + (num2 - (s + 1)), number, (int)(1 + MAX_PATH - (num2 - (s + 1)))); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                    }
                                    else
                                    {
                                        if (num2 == NULL)
                                            lstrcpyn(targetName + (ext - (s + 1)), number, (int)(1 + MAX_PATH - (ext - (s + 1)))); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                        else
                                            lstrcpyn(targetName + (num2 - (s + 1)), number, (int)(1 + MAX_PATH - (num2 - (s + 1)))); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                        lstrcpyn(targetName + strlen(targetName), ext, 1 + MAX_PATH - (int)strlen(targetName));      // "1 +" ensures that overly long names result in exactly MAX_PATH
                                    }
                                    if (strlen(targetName) < MAX_PATH) // name assembly succeeded, otherwise we ignore the result
                                    {
                                        if ((isKnown = ContainsString(usedNames, targetName)) != 0 ||
                                            SalGetFileAttributes(targetPath) != 0xFFFFFFFF)
                                        {
                                            if (!isKnown)
                                                AddStringToNames(usedNames, targetName);
                                            goto _NEXT_2;
                                        }
                                        else
                                        {
                                            strcpy(mapNameBuf, targetName);
                                            mapName = mapNameBuf;
                                        }
                                    }
                                    else
                                        copyNameTooLong = TRUE; // feature 259 (was: the copy went to its source)
                                }
                            }
                            else
                            {
                            _NEXT_3: // pattern "copy of *", then "copy (++val) of *"

                                lstrcpyn(targetName, copyTxt, MAX_PATH);
                                lstrcpyn(targetName + strlen(targetName), " ", MAX_PATH - (int)strlen(targetName));
                                if (++val > 1)
                                {
                                    sprintf(number, "(%d) ", val);
                                    lstrcpyn(targetName + strlen(targetName), number, MAX_PATH - (int)strlen(targetName));
                                }
                                if (ofTxt[0] != ' ' || ofTxt[1] != 0)
                                {
                                    lstrcpyn(targetName + strlen(targetName), ofTxt, MAX_PATH - (int)strlen(targetName));
                                    lstrcpyn(targetName + strlen(targetName), " ", MAX_PATH - (int)strlen(targetName));
                                }
                                lstrcpyn(targetName + strlen(targetName), s + 1, 1 + MAX_PATH - (int)strlen(targetName)); // "1 +" ensures that overly long names result in exactly MAX_PATH
                                if (strlen(targetName) < MAX_PATH)                                                        // name assembly succeeded, otherwise we ignore the result
                                {
                                    if ((isKnown = ContainsString(usedNames, targetName)) != 0 ||
                                        SalGetFileAttributes(targetPath) != 0xFFFFFFFF)
                                    {
                                        if (!isKnown)
                                            AddStringToNames(usedNames, targetName);
                                        goto _NEXT_3;
                                    }
                                    else
                                    {
                                        strcpy(mapNameBuf, targetName);
                                        mapName = mapNameBuf;
                                    }
                                }
                                else
                                    copyNameTooLong = TRUE; // feature 259 (was: the copy went to its source)
                            }
                        }
                    }
                    *targetName = 0; // restore targetPath

                    if (copyNameTooLong) // feature 259: the "name is too long" question (Skip / Skip all / Focus), as for a mask's result (141)
                    {
                        BOOL skip;
                        BuildName(targetPath, s + 1, NULL, &skip, &ErrTooLongTgtNameSkipAll, sourcePath, TRUE);
                        if (!skip) // Focus / Cancel: nothing is copied
                        {
                            SetCurrentDirectoryToSystem();
                            if (usedNames != NULL)
                                delete usedNames;
                            return FALSE;
                        }
                        continue; // Skip: the next item
                    }

                    // store all names of newly created files
                    if (usedNames != NULL)
                    {
                        AddStringToNames(usedNames, mapName == NULL ? s + 1 : mapName);
                    }
                }

                if (attrs & FILE_ATTRIBUTE_DIRECTORY)
                {
                    if (!BuildScriptDir(script, type, sourcePath, sourceSupADS, targetPath,
                                        targetPathState, targetSupADS, targetIsFAT32, NULL,
                                        s + 1, NULL, NULL, mapName, attrs, NULL, TRUE, TRUE,
                                        fastDirectoryMove, NULL, NULL, NULL, srcAndTgtPathsFlags))
                    {
                        SetCurrentDirectoryToSystem();
                        if (usedNames != NULL)
                            delete usedNames;
                        return FALSE;
                    }
                }
                else
                {
                    HANDLE h = SalCreateFile(fileName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                             NULL, OPEN_EXISTING,
                                             FILE_ATTRIBUTE_NORMAL, NULL);
                    DWORD err = NO_ERROR;
                    if (h != INVALID_HANDLE_VALUE)
                    {
                        CQuadWord size;
                        BOOL haveSize = SalGetFileSize(h, size, err);
                        HANDLES(CloseHandle(h));
                        if (haveSize)
                        {
                            err = NO_ERROR;
                            if (!BuildScriptFile(script, type, sourcePath, sourceSupADS, targetPath,
                                                 targetPathState, targetSupADS, targetIsFAT32, NULL,
                                                 s + 1, NULL, size, NULL, mapName, attrs, NULL, TRUE,
                                                 NULL, srcAndTgtPathsFlags))
                            {
                                SetCurrentDirectoryToSystem();
                                if (usedNames != NULL)
                                    delete usedNames;
                                return FALSE;
                            }
                        }
                        else
                        {
                            if (err == NO_ERROR)
                                err = ERROR_ACCESS_DENIED; // we must report some error
                        }
                    }
                    else
                        err = GetLastError();
                    if (err != NO_ERROR)
                    {
                        CSalHeapString message;
                        message.Printf(LoadStrU8(IDS_FILEERRORFORMAT), fileName, GetErrorText(err));
                        SetCurrentDirectoryToSystem();
                        SalMessageBox(HWindow, SalBuiltMsgText(message), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                        if (usedNames != NULL)
                            delete usedNames;
                        return FALSE;
                    }
                }
            }
            else
            {
                CSalHeapString message;
                message.Printf(LoadStrU8(IDS_FILEERRORFORMAT), fileName,
                               GetErrorText(ERROR_INVALID_DATA));
                SetCurrentDirectoryToSystem();
                SalMessageBox(HWindow, SalBuiltMsgText(message), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                if (usedNames != NULL)
                    delete usedNames;
                return FALSE;
            }
        }
        else
        {
            DWORD err = GetLastError();
            CSalHeapString message;
            message.Printf(LoadStrU8(IDS_FILEERRORFORMAT), fileName, GetErrorText(err));
            //      SetCurrentDirectoryToSystem();
            SalMessageBox(HWindow, SalBuiltMsgText(message), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            //      if (usedNames != NULL) delete usedNames;
            //      return FALSE;
        }
    }
    if (usedNames != NULL)
        delete usedNames;

    SetCurrentDirectoryToSystem();

    script->TotalSize = CQuadWord(0, 0);
    for (i = 0; i < script->Count; i++)
        script->TotalSize += script->At(i).Size;
    return TRUE;
}

void CFilesWindow::DropCopyMove(BOOL copy, char* targetPath, CCopyMoveData* data)
{
    CALL_STACK_MESSAGE3("CFilesWindow::DropCopyMove(%d, %s, )", copy, targetPath);
    if (!FilesActionInProgress)
    {
        FilesActionInProgress = TRUE;
        SetForegroundWindow(MainWindow->HWindow); // must activate immediately after the drop
        BeginStopRefresh();                       // otherwise WM_ACTIVATEAPP arrives but won't activate...
        CSalHeapString source; // Move only: the source folder (one folder - panel operations only, not Find), whole
        BOOL sourceIsCut = FALSE;
        COperations* script = NULL;
        if (copy || data->Count <= 0 || source.Copy(data->At(0)->FileName))
            script = new COperations(100, 50, NULL, NULL, NULL);
        if (script == NULL)
            TRACE_E(LOW_MEMORY);
        else
        {
            if (!copy && data->Count > 0)
            {
                sourceIsCut = CutDirectory(source.Get());
                BOOL sameRootPath = HasTheSameRootPath(source.Get(), targetPath);
                script->SameRootButDiffVolume = sameRootPath && !HasTheSameRootPathAndVolume(source.Get(), targetPath);
                script->ShowStatus = !sameRootPath || script->SameRootButDiffVolume;
            }
            if (copy)
                script->ShowStatus = TRUE;
            script->IsCopyOperation = copy;
            script->IsCopyOrMoveOperation = TRUE;

            char caption[200]; // otherwise the LoadStr buffer gets overwritten before being copied to the dialog's local buffer
            if (copy)
                lstrcpyn(caption, LoadStrU8(IDS_COPY), _countof(caption));
            else
                lstrcpyn(caption, LoadStrU8(IDS_MOVE), _countof(caption));

            HWND hFocusedWnd = GetFocus();
            CreateSafeWaitWindow(LoadStrU8(IDS_ANALYSINGDIRTREEESC), NULL, 1000, TRUE, MainWindow->HWindow);
            EnableWindow(MainWindow->HWindow, FALSE);

            HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));

            BOOL res;
            {
                CPackAnsweringHere answering(targetPath, data->Count > 0 ? data->At(0)->FileName : NULL); // feature 559
                res = BuildScriptMain2(script, copy, targetPath, data) && !CSalAnswering::IsGivenUp();
            }

            // swapped so the main window can be activated (must not be disabled), otherwise it switches to another app
            EnableWindow(MainWindow->HWindow, TRUE);
            DestroySafeWaitWindow();

            // if Salamander is active, call SetFocus on the remembered window (SetFocus doesn't work
            // when the main window is disabled - after reactivation/activation of the disabled main window
            // the active panel lacks focus)
            HWND hwnd = GetForegroundWindow();
            while (hwnd != NULL && hwnd != MainWindow->HWindow)
                hwnd = GetParent(hwnd);
            if (hwnd == MainWindow->HWindow)
                SetFocus(hFocusedWnd);

            SetCursor(oldCur);

            BOOL cancel = FALSE;
            if (res)
            {
                BOOL occupiedSpTooBig = script->OccupiedSpace != CQuadWord(0, 0) &&
                                        script->BytesPerCluster != 0 && // we have disk information
                                        script->OccupiedSpace > script->FreeSpace &&
                                        !IsSambaDrivePath(targetPath); // Samba returns an invalid cluster size, so we can rely only on TotalFileSize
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

            // prepare a refresh for non-auto-refreshed directories
            // change in the target directory and its subdirectories
            script->SetWorkPath1(targetPath, TRUE);
            if (sourceIsCut) // a move operation modifies the source as well
            {
                // change in the source directory and its subdirectories
                script->SetWorkPath2(source.Get(), TRUE);
            }

            if (cancel || !res || !StartProgressDialog(script, caption, NULL, NULL))
            {
                UpdateWindow(MainWindow->HWindow);
                if (!script->IsGood())
                    script->ResetState();
                FreeScript(script);
            }
            else
            {
                UpdateWindow(MainWindow->HWindow);
            }
        }
        //---  if any Salamander window activated, suspend mode ends
        EndStopRefresh();
        FilesActionInProgress = FALSE;
    }
}

BOOL CFilesWindow::BuildScriptMain(COperations* script, CActionType type,
                                   char* targetPath, char* mask, int selCount,
                                   int* selection, CFileData* oneFile,
                                   CAttrsData* attrsData, CChangeCaseData* chCaseData,
                                   BOOL onlySize, CCriteriaData* filterCriteria)
{
    CALL_STACK_MESSAGE5("CFilesWindow::BuildScriptMain(, %d, %s, %s, %d, , , , , ,)",
                        type, targetPath, mask, selCount);
    // count == 0, selection == NULL => oneFile points to the current file
    // otherwise selection contains indexes of the count selected items in the filebox
    if (!script->IsGood())
        return FALSE;
    script->TotalSize = CQuadWord(0, 0);
    script->CompressedSize = CQuadWord(0, 0);
    script->OccupiedSpace = CQuadWord(0, 0);
    script->TotalFileSize = CQuadWord(0, 0);

    ConfirmADSLossAll = FALSE;
    ConfirmADSLossSkipAll = FALSE;
    ConfirmCopyLinkContentAll = FALSE;
    ConfirmCopyLinkContentSkipAll = FALSE;
    ErrReadingADSIgnoreAll = FALSE;
    ErrFileSkipAll = FALSE;
    ErrTooLongNameSkipAll = FALSE;
    ErrTooLongDirNameSkipAll = FALSE;
    ErrTooLongTgtNameSkipAll = FALSE;
    ErrTooLongTgtDirNameSkipAll = FALSE;
    ErrTooLongSrcDirNameSkipAll = FALSE;
    ErrListDirSkipAll = FALSE;
    ErrTooBigFileFAT32SkipAll = FALSE;
    ErrGetFileSizeOfLnkTgtIgnAll = FALSE;
    CDirChainScope107 dirChainScope107; // feature 107: the target's identities, read once for this operation

    char fsName[MAX_PATH];

    //---  initialize the build interruption test
    LastTickCount = GetTickCount();

    CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 10> sourcePath; // any path; + extra space for a mask ("\\*")
    if (sourcePath.Get() == NULL)
    {
        TRACE_E(LOW_MEMORY);
        SetCurrentDirectoryToSystem();
        return FALSE;
    }
    // feature 454 (FR-030): in a tree the items are in one folder (FR-032) - the source path is that
    // folder and each item's own name is Name + treeSkip; outside a tree the panel path and Name
    // Counting sizes only reads, so in a tree each item is read in its own folder (the sizes of all
    // shown folders, countSizeMode 2, come from many folders)
    int treeSkip = 0;
    BOOL perItemFolder = IsTreeActive() && type == atCountSize;
    if (perItemFolder)
        strcpy(sourcePath, GetPath());
    else if (!TreeItemsFolder(HWindow, selCount, selection, oneFile, sourcePath, SAL_MAX_PATH_UTF8, &treeSkip))
    {
        SetCurrentDirectoryToSystem();
        return FALSE;
    }

    //---  when copying/moving from CD, clear the read-only attribute
    //     and set CurrentDirectory to the slower medium (feature 454: the medium of the items'
    //     folder - in a tree not the root's, review 4)
    BOOL fastDirectoryMove = TRUE; // Configuration.FastDirectoryMove;
    if (type == atCopy || type == atMove)
    {
        UINT sourceType = DRIVE_REMOTE;
        if (sourcePath[0] != '\\') // not a UNC path (those are always "remote")
        {
            sourceType = MyGetDriveType(sourcePath);
        }

        if (sourceType == DRIVE_REMOTE || sourceType == DRIVE_REMOVABLE)
        {
            SalSetCurrentDirectoryU8(sourcePath); // UTF-8 paths (review 5)
        }
        else
            SalSetCurrentDirectoryU8(targetPath);

        if (sourceType == DRIVE_REMOVABLE)
            script->RemovableSrcDisk = TRUE;

        if (fastDirectoryMove &&                            // fast-dir-move isn't globally disabled
            sourceType == DRIVE_REMOTE && type == atMove && // network disk + move operation
            HasTheSameRootPath(sourcePath, targetPath))     // + within the same drive
        {                                                   // detect Novell disks - fast-directory-move doesn't work on them
            if (IsNOVELLDrive(sourcePath))
                fastDirectoryMove = Configuration.NetwareFastDirMove;
        }

        script->ClearReadonlyMask = 0xFFFFFFFF;
        if (Configuration.ClearReadOnly)
        {
            if (sourceType == DRIVE_REMOTE)
            {
                DWORD dummy, flags;
                fsName[0] = 0;
                if (MyGetVolumeInformation(sourcePath, NULL, NULL, NULL, NULL, 0, NULL, &dummy, &flags, fsName, MAX_PATH) && // UTF-8 (review 5)
                    StrICmp(fsName, "CDFS") == 0)
                {
                    script->ClearReadonlyMask = ~(FILE_ATTRIBUTE_READONLY);
                }
            }
            else
            {
                if (sourceType == DRIVE_CDROM)
                    script->ClearReadonlyMask = ~(FILE_ATTRIBUTE_READONLY);
            }
        }

        // check if the target is removable media (floppy, ZIP) -> a larger buffer is used for speed
        // encoding-check: allow acp-byte-table-on-name - the first byte of a path: a drive letter
        if (LowerCase[*targetPath] >= 'a' && LowerCase[*targetPath] <= 'z' &&
            *(targetPath + 1) == ':')
        {
            char root2[4] = " :\\";
            root2[0] = targetPath[0];
            UINT targetType = SalGetDriveTypeU8(root2);

            if (targetType == DRIVE_REMOVABLE)
                script->RemovableTgtDisk = TRUE;
        }
    }
    else
        script->ClearReadonlyMask = 0xFFFFFFFF;

    // the mask must not be modified via PrepareMask !!! see MaskName()
    // feature 141: the copy was 2 * MAX_PATH and lstrcpyn cut a typed target name at 519 bytes
    // without a word (F5 on one file + a new name of 250 CJK letters = a copy named by the first
    // 173). A mask that does not fit a name's buffer cannot make a name a file system stores
    char nameMask[SAL_FIND_NAME_U8];
    if (mask != NULL)
    {
        if (strlen(mask) >= sizeof(nameMask))
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        strcpy(nameMask, mask);
        mask = nameMask;
    }

    // file access is much faster in the current directory/disk
    if (type != atMove && type != atCopy)
        SalSetCurrentDirectoryU8(GetPath());

    GetAsyncKeyState(VK_ESCAPE); // initialize GetAsyncKeyState - see help

    BOOL sourceSupADS = FALSE;
    BOOL targetSupADS = FALSE;
    BOOL targetIsFAT32 = FALSE;
    CTargetPathState targetPathState = tpsUnknown;
    DWORD srcAndTgtPathsFlags = 0;        // flags only for Copy and Move
    if (type == atMove || type == atCopy) // outside Copy and Move it makes no sense to check
    {
        sourceSupADS = (filterCriteria == NULL || !filterCriteria->IgnoreADS) &&
                       IsPathOnVolumeSupADS(sourcePath, NULL);
        //    BOOL targetSupEFS;
        targetSupADS = IsPathOnVolumeSupADS(targetPath, &targetIsFAT32);
        targetPathState = GetTargetPathState(targetPathState, targetPath);
        script->TargetPathSupADS = targetSupADS;
        //    script->TargetPathSupEFS = targetSupEFS;
        srcAndTgtPathsFlags |= GetPathFlagsForCopyOp(sourcePath, OPFL_SRCPATH_IS_NET, OPFL_SRCPATH_IS_FAST) |
                               GetPathFlagsForCopyOp(targetPath, OPFL_TGTPATH_IS_NET, OPFL_TGTPATH_IS_FAST);
        script->SourcePathIsNetwork = (srcAndTgtPathsFlags & OPFL_SRCPATH_IS_NET) != 0;

        if (filterCriteria != NULL)
        {
            script->OverwriteOlder = filterCriteria->OverwriteOlder;
            script->CopySecurity = filterCriteria->CopySecurity;
            script->PreserveDirTime = filterCriteria->PreserveDirTime;
            script->CopyAttrs = filterCriteria->CopyAttrs;
            script->StartOnIdle = filterCriteria->StartOnIdle;

            if (script->CopySecurity)
            {
                DWORD dummy1, flags;
                char dummy2[MAX_PATH];
                if (MyGetVolumeInformation(targetPath, NULL, NULL, NULL, NULL, 0, NULL, &dummy1, &flags, dummy2, MAX_PATH) &&
                    (flags & FS_PERSISTENT_ACLS) == 0)
                { // wants to copy permissions, but the target path doesn't support them, so we inform the user (the API function for setting security doesn't report any errors — which is poor design)
                    int res = SalMessageBox(HWindow, LoadStrU8(IDS_ACLNOTSUPPORTEDONTGTPATH), LoadStrU8(IDS_QUESTION),
                                            MB_YESNO | MB_ICONQUESTION | MSGBOXEX_ESCAPEENABLED);
                    UpdateWindow(MainWindow->HWindow);
                    if (res == IDNO || res == IDCANCEL) // user chose CANCEL or NO -> abort
                        return FALSE;
                }
            }
        }
    }

    BOOL subDirectories = ((type != atChangeCase) || chCaseData->SubDirs) && type != atConvert;
    BOOL countSize = (type == atCountSize);
    CQuadWord oldTotalSize;

    char* useName = (oneFile != NULL ? oneFile->Name + treeSkip : NULL);
    char* useDOSName = (oneFile != NULL ? oneFile->DosName : NULL);
    if (type == atDelete && selCount <= 1 && oneFile != NULL && oneFile->DosName != NULL)
    {
        char* s = sourcePath + strlen(sourcePath);
        char* end = s;
        if (s > sourcePath && *(s - 1) != '\\')
            *s++ = '\\';
        strcpy(s, oneFile->Name + treeSkip);
        // try whether the file name is valid; if not, try its DOS name
        // (handles files accessible only via Unicode or DOS names)
        if (SalGetFileAttributes(sourcePath) == 0xffffffff)
        {
            DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_INVALID_NAME)
            {
                strcpy(s, oneFile->DosName);
                if (SalGetFileAttributes(sourcePath) != 0xffffffff)
                {
                    useName = oneFile->DosName;
                    useDOSName = NULL;
                }
            }
        }
        *end = 0; // restore sourcePath
    }

    if (selCount > 0 || oneFile != NULL)
    {
        if (type == atMove || type == atCopy) // outside Copy and Move it makes no sense to check
        {
            DWORD d1, d2, d3, d4;
            if (MyGetDiskFreeSpace(targetPath, &d1, &d2, &d3, &d4))
            {
                script->BytesPerCluster = d1 * d2;
                // W2K and later: the product d1 * d2 * d3 did not work on DFS trees, reported by Ludek.Vydra@k2atmitec.cz
                script->FreeSpace = MyGetDiskFreeSpace(targetPath);
            }
        }

        int i = 0;
        do
        {
            if (selCount > 1 || oneFile == NULL)
            {
                oneFile = (selection[i] < Dirs->Count) ? &Dirs->At(selection[i]) : &Files->At(selection[i] - Dirs->Count);
                useName = oneFile->Name + treeSkip; // feature 454: the own name (one folder, TreeItemsFolder)
                useDOSName = oneFile->DosName;
            }
            if (perItemFolder) // feature 454: this item's own folder and name
            {
                treeSkip = TreeNameSkip(oneFile);
                if (!TreeItemFolder(oneFile, sourcePath, SAL_MAX_PATH_UTF8))
                {
                    i++;
                    continue; // cannot be (Name is short, see TreeReadFolderItems): not counted
                }
                useName = oneFile->Name + treeSkip;
            }
            i++;
            // oneFile points to the selected or caret item in the filebox
            if (oneFile->Attr & FILE_ATTRIBUTE_DIRECTORY) // jde o ptDisk
            {
                if (subDirectories)
                {
                    if (countSize)
                    {
                        oldTotalSize = script->TotalSize;
                    }
                    if (!BuildScriptDir(script, type, sourcePath, sourceSupADS, targetPath,
                                        targetPathState, targetSupADS, targetIsFAT32, mask,
                                        useName, useDOSName, attrsData, NULL, oneFile->Attr,
                                        chCaseData, TRUE, onlySize, fastDirectoryMove,
                                        filterCriteria, NULL, &oneFile->LastWrite,
                                        srcAndTgtPathsFlags))
                    {
                        SetCurrentDirectoryToSystem();
                        return FALSE;
                    }
                    if (countSize)
                    {
                        oneFile->SizeValid = 1;
                        oneFile->Size = script->TotalSize - oldTotalSize;
                    }
                }
                else // change-case: selected directories without recurse-sub-dirs
                {    // convert: non-recursive + affects only files -> nothing to do with directories
                    if (type == atChangeCase)
                    {
                        COperation op;
                        op.OpFlags = 0; // case change = rename = report invalid names (not just tolerance of existing ones)
                        op.Opcode = ocMoveDir;
                        op.Size = MOVE_DIR_SIZE;
                        op.Attr = oneFile->Attr;
                        BOOL skip;
                        if ((op.SourceName = BuildName(sourcePath, useName, NULL, &skip,
                                                       &ErrTooLongDirNameSkipAll, sourcePath)) == NULL)
                        {
                            if (!skip)
                            {
                                SetCurrentDirectoryToSystem();
                                return FALSE;
                            }
                        }
                        else
                        {
                            if ((op.TargetName = BuildName(sourcePath, useName)) == NULL) // too long name already handled by previous condition
                            {
                                free(op.SourceName);
                                SetCurrentDirectoryToSystem();
                                return FALSE;
                            }
                            int offset = (int)strlen(op.SourceName) - (int)strlen(useName);
                            AlterFileName(op.TargetName + offset, op.SourceName + offset, -1,
                                          chCaseData->FileNameFormat, chCaseData->Change, TRUE);
                            BOOL sameName = strcmp(op.SourceName + offset, op.TargetName + offset) == 0;
                            if (!sameName)
                                script->Add(op);
                            if (sameName || !script->IsGood())
                            {
                                free(op.SourceName);
                                free(op.TargetName);
                                if (!sameName)
                                {
                                    script->ResetState();
                                    SetCurrentDirectoryToSystem();
                                    return FALSE;
                                }
                            }
                        }
                    }
                }
            }
            else
            {
                CFileData maskTmp; // feature 454: the masks match the item's own name, not the relative one
                if (filterCriteria == NULL || filterCriteria->AgreeMasksAndAdvanced(TreeDisplayData(oneFile, &maskTmp)))
                {
                    if (!BuildScriptFile(script, type, sourcePath, sourceSupADS, targetPath,
                                         targetPathState, targetSupADS, targetIsFAT32, mask,
                                         useName, useDOSName, oneFile->Size, attrsData, NULL,
                                         oneFile->Attr, chCaseData, onlySize, NULL,
                                         srcAndTgtPathsFlags))
                    {
                        SetCurrentDirectoryToSystem();
                        return FALSE;
                    }
                }
            }
        } while (i < selCount);
    }

    SetCurrentDirectoryToSystem();
    int i;
    for (i = 0; i < script->Count; i++)
        script->TotalSize += script->At(i).Size;
    return TRUE;
}

// The names of the alternate data streams of 'fileName' for the question before they are lost. FALSE =
// nothing to ask about (no streams, or only one nobody misses). TRUE = ask, with 'names' as the text;
// feature 526: also when the names cannot be read ('names' is then the error) - without a question the
// streams would be lost silently. The names are UTF-8 and complete (salstreamlist.h).
static BOOL GetADSStreamsNames(CSalHeapString& names, const char* fileName, BOOL isDir)
{
    names.Free();
    wchar_t** streamNames = NULL;
    int streamNamesCount = 0;
    BOOL lowMemory = FALSE;
    DWORD winError = NO_ERROR;
    BOOL hasADS = CheckFileOrDirADS(fileName, isDir, NULL, &streamNames, &streamNamesCount, &lowMemory,
                                    &winError, 0, NULL, NULL);
    if (hasADS && !lowMemory && streamNames != NULL)
    {
        BOOL ask = !SalStreamsNotWorthAsking(streamNames, streamNamesCount);
        if (ask && !SalStreamNamesToU8(streamNames, streamNamesCount, names))
            lowMemory = TRUE;
        for (int i = 0; i < streamNamesCount; i++)
            free(streamNames[i]);
        free(streamNames);
        if (!lowMemory)
            return ask;
    }
    else
    {
        if (!hasADS && !lowMemory && winError == NO_ERROR)
            return FALSE; // the streams are gone meanwhile
    }
    if (winError == NO_ERROR)
        winError = ERROR_NOT_ENOUGH_MEMORY;
    names.Copy(GetErrorText(winError)); // on failure Text() is "", the question is asked anyway
    return TRUE;
}

BOOL CFilesWindow::BuildScriptDir(COperations* script, CActionType type, char* sourcePath,
                                  BOOL sourcePathSupADS, char* targetPath,
                                  CTargetPathState targetPathState, BOOL targetPathSupADS,
                                  BOOL targetPathIsFAT32, char* mask, char* dirName,
                                  char* dirDOSName, CAttrsData* attrsData, char* mapName,
                                  DWORD sourceDirAttr, CChangeCaseData* chCaseData, BOOL firstLevelDir,
                                  BOOL onlySize, BOOL fastDirectoryMove, CCriteriaData* filterCriteria,
                                  BOOL* canDelUpperDirAfterMove, FILETIME* sourceDirTime,
                                  DWORD srcAndTgtPathsFlags)
{
    SLOW_CALL_STACK_MESSAGE16("CFilesWindow::BuildScriptDir(, %d, %s, %d, %s, %d, %d, %d, %s, %s, , , %s, 0x%X, , %d, %d, %d, , , , 0x%X)",
                              type, sourcePath, sourcePathSupADS, targetPath,
                              targetPathState, targetPathSupADS, targetPathIsFAT32,
                              mask, dirName, mapName, sourceDirAttr, firstLevelDir, onlySize,
                              fastDirectoryMove, srcAndTgtPathsFlags);
    CSalHeapString text; // error/confirm messages, with whole paths
    // feature 012: finalName holds a full long-path scratch name; this
    // function recurses per directory level, so it is heap-backed (a
    // SAL_MAX_PATH_UTF8 stack array per level would overflow the stack on deep
    // trees) and released on every return by the holder's destructor
    struct CFinalNameBuf
    {
        char* P;
        CFinalNameBuf() { P = (char*)malloc(SAL_MAX_PATH_UTF8); }
        ~CFinalNameBuf()
        {
            if (P != NULL)
                free(P);
        }
    } finalNameBuf;
    if (finalNameBuf.P == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    char* finalName = finalNameBuf.P;
    BOOL sourcePathIsNet = (srcAndTgtPathsFlags & OPFL_SRCPATH_IS_NET) != 0; // valid only for atCopy and atMove

    script->DirsCount++;
    COperation op;
    //---  if it's necessary to create the directory targetPath + dirName (for Copy and Move)
    char* sourceEnd = sourcePath + strlen(sourcePath);
    char *st, *s = dirName;
    if (*(sourceEnd - 1) != '\\')
    {
        *sourceEnd = '\\';
        st = sourceEnd + 1;
    }
    else
        st = sourceEnd;
    if (st - sourcePath + strlen(dirName) >= SAL_MAX_PATH_UTF8 - 2) // long-path capable (feature 027; was MAX_PATH-2, which
    {                                                               // rejected folder ops in long-path dirs even though the
        *sourceEnd = 0;                                             // W-API enumeration below handles them)
        text.Printf(LoadStrU8(IDS_NAMEISTOOLONG), dirName, sourcePath); // UTF-8 template: the composed text is UTF-8 (feature 127)
        BOOL skip = TRUE;
        if (!ErrTooLongSrcDirNameSkipAll)
        {
            MSGBOXEX_PARAMS params;
            memset(&params, 0, sizeof(params));
            params.HParent = HWindow;
            params.Flags = MSGBOXEX_YESNOOKCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
            params.Caption = LoadStrU8(IDS_ERRORBUILDINGSCRIPT);
            params.Text = SalBuiltMsgText(text);
            char aliasBtnNames[200];
            /* used by export_mnu.py script that generates salmenu.mnu for the Translator
               we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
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
            if (msgRes != DIALOG_YES /* Skip */ && msgRes != DIALOG_NO /* Skip All */)
                skip = FALSE;
            if (msgRes == DIALOG_NO /* Skip All */)
                ErrTooLongSrcDirNameSkipAll = TRUE;
            if (msgRes == DIALOG_OK /* Focus */)
                MainWindow->PostFocusNameInPanel(PANEL_SOURCE, sourcePath, dirName);
        }
        return skip;
    }
    while (*s != 0)
        *st++ = *s++;
    *st = 0;
    //---  build the path to targetDirName
    char* targetEnd = NULL;
    BOOL checkNewDirName = FALSE;
    if (targetPath != NULL)
    {
        int targetLen = (int)strlen(targetPath);
        targetEnd = targetPath + targetLen;
        if (*(targetEnd - 1) != '\\')
        {
            *targetEnd = '\\';
            targetLen++;
        }
        char* s2;
        BOOL nameTooLong = FALSE; // feature 141: the mask's result is not a name that can be used
        if (mapName == NULL)
        {
            // Petr: a bit of a hack: the *.* mask doesn't produce a copy of the source name, which is a problem when copying
            // directories with invalid names, e.g. "c   ..." + "*.*" = "c   ", so we'll help ourselves a bit and
            // change the mask to NULL = a simple textual copy of the name
            char* opMask = mask != NULL && strcmp(mask, "*.*") == 0 ? NULL : mask;
            // feature 141: the size passed here was 2 * MAX_PATH + 200 although the buffer is a
            // whole path's - a directory name of 240 to 255 CJK letters was cut at 719 bytes (with
            // the default mask by lstrcpyn, inside a letter). A result that does not fit, or that
            // the mask made longer than a file system's name, goes the "too long name" way below
            s2 = MaskNameChecked(finalName, SAL_MAX_PATH_UTF8, dirName, opMask, &nameTooLong);
            if (!nameTooLong && opMask != NULL)
            {
                nameTooLong = SalNameTooLongForFileSystemU8(s2);
                checkNewDirName = strcmp(s2, dirName) != 0;
            }
            if (nameTooLong)
                s2 = dirName; // the name shown in the message
        }
        else
            s2 = mapName;
        if (nameTooLong || strlen(s2) + targetLen >= SAL_MAX_PATH_UTF8) // long-path capable (feature 027; was PATH_MAX_PATH, which
        {                                                // rejected copying a folder into a long-path target)
            *sourceEnd = 0;                              // restoring sourcePath
            *targetEnd = 0;                              // restoring targetPath
            text.Printf(LoadStrU8(IDS_TOOLONGNAME2), targetPath, s2); // UTF-8 template: the composed text is UTF-8 (feature 127)
            BOOL skip = TRUE;
            if (!ErrTooLongTgtDirNameSkipAll)
            {
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = HWindow;
                params.Flags = MSGBOXEX_YESNOOKCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
                params.Caption = LoadStrU8(IDS_ERRORBUILDINGSCRIPT);
                params.Text = SalBuiltMsgText(text);
                char aliasBtnNames[200];
                /* used by export_mnu.py script that generates salmenu.mnu for the Translator
                   we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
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
                if (msgRes != DIALOG_YES /* Skip */ && msgRes != DIALOG_NO /* Skip All */)
                    skip = FALSE;
                if (msgRes == DIALOG_NO /* Skip All */)
                    ErrTooLongTgtDirNameSkipAll = TRUE;
                if (msgRes == DIALOG_OK /* Focus */)
                    MainWindow->PostFocusNameInPanel(PANEL_SOURCE, sourcePath, sourceEnd + 1);
            }
            return skip;
        }
        strcpy(targetPath + targetLen, s2);
        targetPathState = GetTargetPathState(targetPathState, targetPath);
    }
    //---
    // feature 062 (contract C3): only genuine links (volume mount points, junctions,
    // symlinks - GetReparsePointDestination succeeds exactly for those) get the
    // protective "remove the link, not the target" handling; other reparse
    // directories (cloud placeholders, e.g. OneDrive) are plain directories - the
    // worker's link executor refuses their tag with ERROR_REPARSE_TAG_MISMATCH, so
    // they used to be undeletable on this route
    // feature 197: decided by DeleteAsDirLink - GetReparsePointDestination failed for a path past
    // its buffer (about 780 characters) and such a junction was emptied like a folder: the files of
    // its TARGET were deleted; now a link is never descended into when it cannot be told apart
    if (type == atDelete && (sourceDirAttr & FILE_ATTRIBUTE_REPARSE_POINT) && DeleteAsDirLink(sourcePath))
    { // deleting links (volume mount points + junction points + symlinks)
        op.Opcode = ocDeleteDirLink;
        op.OpFlags = 0;
        op.Size = DELETE_DIRLINK_SIZE;
        op.Attr = sourceDirAttr;
        if ((op.SourceName = BuildName(sourcePath, NULL)) == NULL)
        {
            *sourceEnd = 0; // restoring sourcePath
            return FALSE;
        }
        op.TargetName = NULL;
        *sourceEnd = 0; // restoring sourcePath
        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            return FALSE;
        }
        else
            return TRUE;
    }
    //---
    if (type == atDelete && Configuration.CnfrmSHDirDel &&
        (sourceDirAttr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))
    {
        int res = IDCANCEL; // low memory: nothing is deleted without the question
        if (text.Printf(LoadStrU8(IDS_DELETESHDIR), sourcePath))
        {
            res = SalMessageBox(MainWindow->HWindow, text.Get(), LoadStrU8(IDS_QUESTION),
                                MB_YESNOCANCEL | MB_ICONQUESTION);
            UpdateWindow(MainWindow->HWindow);
        }
        else
            TRACE_E(LOW_MEMORY);
        if (res == IDNO || res == IDCANCEL) // if CANCEL or NO was chosen, we end or skip the directory
        {
            *sourceEnd = 0; // restoring sourcePath
            if (targetEnd != NULL)
                *targetEnd = 0; // restoring targetPath
            return res == IDNO;
        }
    }
    //---  feature 107: the target is the source folder under another path, or (a move) inside it;
    //     the same path by name keeps its handling below (a copy refused at the folder since 155)
    if ((type == atCopy || type == atMove) && firstLevelDir && targetPath != NULL &&
        !SalNameEqualOrdinalCI(sourcePath, -1, targetPath, -1))
    {
        CSalHeapString tgtDir; // T: targetPath up to the name appended above
        int msg = 0;
        if (tgtDir.Printf("%.*s", (int)(targetEnd - targetPath), targetPath))
        {
            char* t = tgtDir.Get();
            int tl = (int)strlen(t);
            if (tl > 3 && t[tl - 1] == '\\') // "C:\" keeps its backslash
                t[tl - 1] = 0;
            msg = DirTargetIsSource107(type, sourcePath, sourceDirAttr, t, targetPath,
                                       targetPathState == tpsEncryptedExisting || targetPathState == tpsNotEncryptedExisting);
        }
        else
            msg = type == atMove ? IDS_CANNOTMOVEDIRTOITSELF : 0; // low memory: a move is not risked
        if (msg != 0)
        {
            *sourceEnd = 0; // restoring sourcePath
            *targetEnd = 0; // restoring targetPath
            SalMessageBox(MainWindow->HWindow, LoadStrU8(msg), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
    }
    //--- feature 155: a folder copied onto itself by name is refused as a folder - it descended and
    //    BuildScriptFile refused its first file ("Cannot copy a file to itself."; an empty folder not
    //    at all); the move's same-name branch follows (feature 195: not another name in a
    //    case-sensitive folder)
    if (type == atCopy && targetPath != NULL && SalNameEqualOrdinalCI(sourcePath, -1, targetPath, -1) &&
        !CopyTargetIsAnotherName(sourcePath, targetPath))
    {
        *sourceEnd = 0; // restoring sourcePath
        *targetEnd = 0; // restoring targetPath
        SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_CANNOTCOPYDIRTOITSELF),
                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    //---
    if (type == atMove)
    {
        if (strcmp(sourcePath, targetPath) == 0) // nothing to do, bail out
        {
            *sourceEnd = 0; // restoring sourcePath
            *targetEnd = 0; // restoring targetPath
            SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_CANNOTMOVEDIRTOITSELF),
                          LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        BOOL sameDisk;
        sameDisk = FALSE;
        if (fastDirectoryMove &&
            !script->CopySecurity && // if permissions are to be copied, the entire directory cannot be moved (each file must let the system refresh its inherited permissions)
            (script->CopyAttrs ||    // when copying attributes, the heuristic for setting the Encrypted attribute is skipped
             targetPathState != tpsEncryptedExisting &&
                 targetPathState != tpsEncryptedNotExisting) && // if Encrypted attributes must be set, the entire directory cannot be moved (its contents must be checked)
            (filterCriteria == NULL || !filterCriteria->UseMasks &&
                                           !filterCriteria->UseAdvanced && !filterCriteria->SkipEmptyDirs)) // if files or directories are filtered, the entire directory cannot be moved
        {
            sameDisk = !script->SameRootButDiffVolume &&
                       HasTheSameRootPath(sourcePath, targetPath); // same disk (UNC and standard)
        }
        else
            sameDisk = SalNameEqualOrdinalCI(sourcePath, -1, targetPath, -1); // jen rename (feature 092: the file system's rule)
        if (sameDisk)
        {
            // feature 092: a change of case only is one rename, also for letters outside ASCII (with
            // the byte fold it went to the "merge into an existing directory" branch below)
            if (SalNameEqualOrdinalCI(sourcePath, -1, targetPath, -1) ||
                targetPathState == tpsEncryptedNotExisting || targetPathState == tpsNotEncryptedNotExisting) // target directory doesn't exist
            {
                if (!script->FastMoveUsed)
                    script->FastMoveUsed = TRUE;
                op.Opcode = ocMoveDir;
                op.OpFlags = checkNewDirName ? 0 : OPFL_IGNORE_INVALID_NAME;
                op.Size = MOVE_DIR_SIZE;
                op.Attr = sourceDirAttr;
                if ((op.SourceName = BuildName(sourcePath, NULL)) == NULL)
                {
                _ERROR:

                    *sourceEnd = 0; // restoring sourcePath
                    *targetEnd = 0; // restoring targetPath
                    return FALSE;
                }
                if ((op.TargetName = BuildName(targetPath, NULL)) == NULL)
                {
                    free(op.SourceName);
                    goto _ERROR;
                }
                *sourceEnd = 0; // restoring sourcePath
                *targetEnd = 0; // restoring targetPath
                script->Add(op);
                if (!script->IsGood())
                {
                    script->ResetState();
                    free(op.SourceName);
                    free(op.TargetName);
                    return FALSE;
                }
                else
                    return TRUE;
            }
        }
    }

    int createDirIndex = -1;
    CQuadWord dirStartTotalFileSize = script->TotalFileSize;
    CQuadWord dirStreamsSize(0, 0), dirStreamsOccupied(0, 0); // feature 539: the directory's own streams, as added to the totals
    if (type == atCopy || type == atMove) // create the target directory
    {
        srcAndTgtPathsFlags &= ~(OPFL_SRCPATH_IS_NET | OPFL_SRCPATH_IS_FAST);
        srcAndTgtPathsFlags |= GetPathFlagsForCopyOp(sourcePath, OPFL_SRCPATH_IS_NET, OPFL_SRCPATH_IS_FAST);
        if (targetPathState == tpsEncryptedExisting || targetPathState == tpsNotEncryptedExisting) // target directory exists, get to know its flags (otherwise inherit flags from the parent target directory)
        {
            srcAndTgtPathsFlags &= ~(OPFL_TGTPATH_IS_NET | OPFL_TGTPATH_IS_FAST);
            srcAndTgtPathsFlags |= GetPathFlagsForCopyOp(targetPath, OPFL_TGTPATH_IS_NET, OPFL_TGTPATH_IS_FAST);
        }

        BOOL dirCreated = FALSE;
        if (sourcePathSupADS)
        {
            // feature 539: for an existing target directory too - a move deletes the source directory at the
            // end and its streams were lost without a word (the worker merges them, see DoCreateDir)
            if (targetPathSupADS || !ConfirmADSLossAll) // if ADS should not be ignored
            {
                if (script->BytesPerCluster == 0)
                    TRACE_E("How is it possible that script->BytesPerCluster is not yet set???");

                CQuadWord adsSize;
                CQuadWord adsOccupiedSpace;
                DWORD adsWinError;

            READADS_AGAIN:

                if (CheckFileOrDirADS(sourcePath, TRUE, &adsSize, NULL, NULL, NULL, &adsWinError,
                                      script->BytesPerCluster, &adsOccupiedSpace, NULL))
                { // the source directory has ADS, they must be copied to the target directory
                    if (targetPathSupADS)
                    {
                        script->OccupiedSpace += adsOccupiedSpace;
                        script->TotalFileSize += adsSize;
                        dirStreamsSize = adsSize;
                        dirStreamsOccupied = adsOccupiedSpace;

                        op.Opcode = ocCreateDir;
                        op.OpFlags = OPFL_COPY_ADS | (checkNewDirName ? 0 : OPFL_IGNORE_INVALID_NAME);
                        if (!script->CopyAttrs && // when copying attributes, the heuristic for setting the Encrypted attribute is skipped
                            ((sourceDirAttr & FILE_ATTRIBUTE_ENCRYPTED) || targetPathState == tpsEncryptedExisting ||
                             targetPathState == tpsEncryptedNotExisting))
                        {
                            op.OpFlags |= OPFL_AS_ENCRYPTED;
                        }
                        if (type == atMove && !script->ShowStatus)
                            script->ShowStatus = TRUE; // if moving the whole directory is impossible (reasons above) and ADS must be copied, we need to show the status
                        op.Size = CREATE_DIR_SIZE + adsSize;
                        op.Attr = sourceDirAttr;
                        if ((op.SourceName = BuildName(sourcePath, NULL)) == NULL)
                            goto _ERROR;
                        if ((op.TargetName = BuildName(targetPath, NULL)) == NULL)
                        {
                            free(op.SourceName);
                            goto _ERROR;
                        }
                        createDirIndex = script->Add(op);
                        if (!script->IsGood())
                        {
                            free(op.SourceName);
                            free(op.TargetName);
                            script->ResetState();
                            goto _ERROR;
                        }
                        dirCreated = TRUE;
                    }
                    else // copying to a non-NTFS filesystem (prompt to discard ADS)
                    {
                        int res;
                        if (ConfirmADSLossAll)
                            res = IDYES;
                        else
                        {
                            if (ConfirmADSLossSkipAll)
                                res = IDB_SKIP;
                            else
                            {
                                CSalHeapString streamNames;
                                if (!GetADSStreamsNames(streamNames, sourcePath, TRUE))
                                    res = IDYES;
                                else
                                {
                                    res = (int)CConfirmADSLossDlg(HWindow, FALSE, sourcePath, streamNames.Text(), type == atMove).Execute();
                                }
                            }
                        }
                        switch (res)
                        {
                        case IDB_ALL:
                            ConfirmADSLossAll = TRUE; // intentional fallthrough
                        case IDYES:
                            break; // we will ignore ADS, so they won't be copied/moved (and will be completely lost)

                        case IDB_SKIPALL:
                            ConfirmADSLossSkipAll = TRUE; // intentional fallthrough
                        case IDB_SKIP:
                        {
                            *sourceEnd = 0; // restoring sourcePath
                            *targetEnd = 0; // restoring targetPath
                            // feature 539: this directory stays, so the one around it cannot be deleted (it was tried,
                            // which took its read-only attribute and ended with an error message)
                            if (canDelUpperDirAfterMove != NULL)
                                *canDelUpperDirAfterMove = FALSE;
                            return TRUE;
                        }

                        case IDCANCEL:
                        default: // the question could not be opened: never go on without an answer (feature 526)
                        {
                            *sourceEnd = 0; // restoring sourcePath
                            *targetEnd = 0; // restoring targetPath
                            return FALSE;
                        }
                        }
                    }
                }
                else // an error occurred or no ADS
                {
                    if (adsWinError != NO_ERROR &&                                                                    // an error occurred
                        (adsWinError != ERROR_INVALID_FUNCTION || StrNICmp(sourcePath, "\\\\tsclient\\", 11) != 0) && // paths to local disks in Terminal Server do not support listing ADS (even though ADS is otherwise supported)
                        (adsWinError != ERROR_INVALID_PARAMETER && adsWinError != ERROR_NO_MORE_ITEMS ||
                         !sourcePathIsNet)) // mounted FAT/FAT32 disk cannot be reliably detected on a network disk (e.g. \petr\f\drive_c) plus a Novell NetWare volume browsed via NDS appears to be NTFS so we try to read ADS, which reports this error
                    {
                        if ((sourceDirAttr & FILE_ATTRIBUTE_REPARSE_POINT) == 0) // it's not a link (for a link, the content does not have to be copied)
                        {
                            // first we try whether an error occurs even when listing the directory - such an error
                            // is easier to understand, so we show it first (before the ADS read error)
                            lstrcpyn(finalName, sourcePath, SAL_MAX_PATH_UTF8);
                            if (SalPathAppend(finalName, "*", SAL_MAX_PATH_UTF8))
                            {
                                WIN32_FIND_DATAW fW;
                                HANDLE search = SalFindFirstFile(finalName, &fW);
                                if (search == INVALID_HANDLE_VALUE)
                                {
                                    DWORD err = GetLastError();
                                    if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
                                    {
                                        text.Printf(LoadStrU8(IDS_CANNOTREADDIR), sourcePath, GetErrorText(err));
                                        BOOL skip = TRUE;
                                        if (!ErrListDirSkipAll)
                                        {
                                            MSGBOXEX_PARAMS params;
                                            memset(&params, 0, sizeof(params));
                                            params.HParent = MainWindow->HWindow;
                                            params.Flags = MB_YESNOCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
                                            params.Caption = LoadStrU8(IDS_ERRORTITLE);
                                            params.Text = SalBuiltMsgText(text);
                                            char aliasBtnNames[200];
                                            /* used by export_mnu.py script that generates salmenu.mnu for the Translator
                                               we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MSGBOXBTN_SKIP
  {MNTT_IT, IDS_MSGBOXBTN_SKIPALL
  {MNTT_PE, 0
};
*/
                                            sprintf(aliasBtnNames, "%d\t%s\t%d\t%s",
                                                    DIALOG_YES, LoadStrU8(IDS_MSGBOXBTN_SKIP),
                                                    DIALOG_NO, LoadStrU8(IDS_MSGBOXBTN_SKIPALL));
                                            params.AliasBtnNames = aliasBtnNames;
                                            int msgRes = SalMessageBoxEx(&params);
                                            if (msgRes != DIALOG_YES /* Skip */ && msgRes != DIALOG_NO /* Skip All */)
                                                skip = FALSE;
                                            if (msgRes == DIALOG_NO /* Skip All */)
                                                ErrListDirSkipAll = TRUE;
                                        }
                                        *sourceEnd = 0; // restoring sourcePath
                                        *targetEnd = 0; // restoring targetPath
                                        return skip;
                                    }
                                }
                                else
                                    SalFindClose(search);
                            }
                        }

                        // directory listing succeeded (or an unexpected error occurred), report an ADS error
                        int res;
                        if (ErrReadingADSIgnoreAll)
                            res = IDB_IGNORE;
                        else
                        {
                            res = (int)CErrorReadingADSDlg(HWindow, sourcePath, GetErrorText(adsWinError)).Execute();
                        }
                        switch (res)
                        {
                        case IDRETRY:
                            goto READADS_AGAIN;

                        case IDB_IGNOREALL:
                            ErrReadingADSIgnoreAll = TRUE; // intentional fallthrough
                        case IDB_IGNORE:
                            break;

                        default: // the question could not be opened
                        case IDCANCEL:
                        {
                            *sourceEnd = 0; // restoring sourcePath
                            *targetEnd = 0; // restoring targetPath
                            return FALSE;
                        }
                        }
                    }
                }
            }
        }
        if (!dirCreated)
        {
            op.Opcode = ocCreateDir;
            op.OpFlags = checkNewDirName ? 0 : OPFL_IGNORE_INVALID_NAME;
            if (!script->CopyAttrs && // when copying attributes, the heuristic for setting the Encrypted attribute is skipped
                ((sourceDirAttr & FILE_ATTRIBUTE_ENCRYPTED) || targetPathState == tpsEncryptedExisting ||
                 targetPathState == tpsEncryptedNotExisting))
            {
                op.OpFlags |= OPFL_AS_ENCRYPTED;
            }
            op.Size = CREATE_DIR_SIZE;
            op.Attr = sourceDirAttr;
            if ((op.SourceName = BuildName(sourcePath, NULL)) == NULL)
                goto _ERROR;
            if ((op.TargetName = BuildName(targetPath, NULL)) == NULL)
            {
                free(op.SourceName);
                goto _ERROR;
            }
            createDirIndex = script->Add(op);
            if (!script->IsGood())
            {
                script->ResetState();
                free(op.SourceName);
                free(op.TargetName);
                goto _ERROR;
            }
        }
    }

    if (type == atChangeAttrs)
    {
        op.Opcode = ocChangeAttrs;
        op.OpFlags = 0;
        op.Size = CHATTRS_FILE_SIZE;
        op.Attr = sourceDirAttr;
        if ((op.SourceName = BuildName(sourcePath, NULL)) == NULL)
        {
            *sourceEnd = 0; // restoring sourcePath
            return FALSE;
        }
        op.TargetName = (char*)(DWORD_PTR)((sourceDirAttr & attrsData->AttrAnd) | attrsData->AttrOr);
        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            *sourceEnd = 0; // restoring sourcePath
            return FALSE;
        }

        if (!attrsData->SubDirs)
        {
            *sourceEnd = 0; // restoring sourcePath
            return TRUE;
        }
    }

    BOOL copyMoveDirIsLink = FALSE;
    BOOL copyMoveSkipLinkContent = FALSE;
    if ((type == atCopy || type == atMove) && // if it's a link, determine whether to skip or copy its content
        (sourceDirAttr & FILE_ATTRIBUTE_REPARSE_POINT))
    {
        copyMoveDirIsLink = TRUE;
        int res;
        if (ConfirmCopyLinkContentAll)
            res = IDYES;
        else
        {
            if (ConfirmCopyLinkContentSkipAll)
                res = IDB_SKIP;
            else
            {
                CSalHeapString details;
                CSalMaxPathBuffer junctionOrSymlinkTgt; // a target of any length ("unable to resolve" from 260 bytes on)
                int repPointType;
                if (junctionOrSymlinkTgt.Get() != NULL &&
                    GetReparsePointDestination(sourcePath, junctionOrSymlinkTgt, junctionOrSymlinkTgt.Size(), &repPointType, FALSE))
                {
                    if (repPointType == 1 /* MOUNT POINT */)
                        details.Copy(LoadStrU8(IDS_VOLMOUNTPOINT));
                    else if (details.Printf(LoadStrU8(repPointType == 2 /* JUNCTION POINT */ ? IDS_INFODLGTYPE9 : IDS_INFODLGTYPE10),
                                            junctionOrSymlinkTgt.Get()))
                    {
                        char* detailsTxt = details.Get();
                        int len = (int)strlen(detailsTxt);
                        if (detailsTxt[0] == '(')
                            memmove(detailsTxt, detailsTxt + 1, --len + 1);
                        if (len > 0 && detailsTxt[len - 1] == ')')
                            detailsTxt[--len] = 0;
                    }
                }
                else
                    details.Copy(LoadStrU8(IDS_UNABLETORESOLVELINK));

                res = (int)CConfirmLinkTgtCopyDlg(HWindow, sourcePath, SalBuiltMsgText(details)).Execute();
            }
        }
        switch (res)
        {
        case IDB_ALL:
            ConfirmCopyLinkContentAll = TRUE; // intentional fallthrough
        case IDYES:
            break; // copy the link content to the target

        case IDB_SKIPALL:
            ConfirmCopyLinkContentSkipAll = TRUE; // intentionalfallthrough
        case IDB_SKIP:
            copyMoveSkipLinkContent = TRUE;
            break; // skip the link content (do not copy)

        case IDCANCEL:
        {
            *sourceEnd = 0; // restoring sourcePath
            *targetEnd = 0; // restoring targetPath
            return FALSE;
        }
        }
    }
    //---  build the path to sourceDirName and start searching for contained files
    BOOL delDirectory = TRUE;       // delete a non-empty directory?
    BOOL delDirectoryReturn = TRUE; // return value when a non-empty directory isn't removed
    BOOL canDelDirAfterMove = TRUE; // Move only: FALSE if not everything is moved (filter skipped something), source directory can't be removed (won't be empty)
    // feature 213: Change Attributes / Change Case / Convert with subdirectories change the link's
    // entry (its attributes, its name), never the content of its TARGET (outside the selection) - a
    // junction / directory symbolic link (DeleteAsDirLink, fail closed, as Delete) is not walked
    BOOL keepLinkContent = (type == atChangeAttrs || type == atChangeCase || type == atRecursiveConvert) &&
                           (sourceDirAttr & FILE_ATTRIBUTE_REPARSE_POINT) && DeleteAsDirLink(sourcePath);
    if ((!copyMoveDirIsLink || !copyMoveSkipLinkContent) && !keepLinkContent)
    {
        WIN32_FIND_DATAW fW;
        strcpy(st, "\\*");
        HANDLE search = SalFindFirstFile(sourcePath, &fW);
        *st = 0; // remove "\\*"
        if (search == INVALID_HANDLE_VALUE)
        {
            DWORD err = GetLastError();
            if (err == ERROR_PATH_NOT_FOUND && type == atCountSize && dirDOSName != NULL && strcmp(dirName, dirDOSName) != 0)
            { // workaround for computing the size of a directory that must be accessed via DOS-name when we can't handle the UNICODE name (the multibyte version converted back to UNICODE doesn't match the original)
                lstrcpyn(finalName, sourcePath, SAL_MAX_PATH_UTF8);
                if (CutDirectory(finalName) &&
                    SalPathAppend(finalName, dirDOSName, SAL_MAX_PATH_UTF8) &&
                    SalPathAppend(finalName, "*", SAL_MAX_PATH_UTF8))
                {
                    search = SalFindFirstFile(finalName, &fW);
                    if (search != INVALID_HANDLE_VALUE)
                    {
                        strcpy(*sourceEnd == '\\' ? sourceEnd + 1 : sourceEnd, dirDOSName); // modify sourcePath (it's used further for handling found files and directories)
                        goto BROWSE_DIR;
                    }
                }
            }
            if (err != ERROR_FILE_NOT_FOUND && err != ERROR_NO_MORE_FILES)
            {
                text.Printf(LoadStrU8(IDS_CANNOTREADDIR), sourcePath, GetErrorText(err));
                *sourceEnd = 0; // restoring sourcePath
                if (targetEnd != NULL)
                    *targetEnd = 0; // restoring targetPath
                BOOL skip = TRUE;
                if (!ErrListDirSkipAll)
                {
                    MSGBOXEX_PARAMS params;
                    memset(&params, 0, sizeof(params));
                    params.HParent = MainWindow->HWindow;
                    params.Flags = MB_YESNOCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
                    params.Caption = LoadStrU8(IDS_ERRORTITLE);
                    params.Text = SalBuiltMsgText(text);
                    char aliasBtnNames[200];
                    /* used by export_mnu.py script that generates salmenu.mnu for the Translator
                       we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MSGBOXBTN_SKIP
  {MNTT_IT, IDS_MSGBOXBTN_SKIPALL
  {MNTT_PE, 0
};
*/
                    sprintf(aliasBtnNames, "%d\t%s\t%d\t%s",
                            DIALOG_YES, LoadStrU8(IDS_MSGBOXBTN_SKIP),
                            DIALOG_NO, LoadStrU8(IDS_MSGBOXBTN_SKIPALL));
                    params.AliasBtnNames = aliasBtnNames;
                    int msgRes = SalMessageBoxEx(&params);
                    if (msgRes != DIALOG_YES /* Skip */ && msgRes != DIALOG_NO /* Skip All */)
                        skip = FALSE;
                    if (msgRes == DIALOG_NO /* Skip All */)
                        ErrListDirSkipAll = TRUE;
                }
                if (!skip)
                    return FALSE;
                UpdateWindow(MainWindow->HWindow);
            }
            else
            {
                *sourceEnd = 0; // restoring sourcePath
                if (targetEnd != NULL)
                    *targetEnd = 0; // restoring targetPath
            }
        }
        else
        {

        BROWSE_DIR:

            //---  browse the directory
            BOOL askDirDelete = (type == atDelete && firstLevelDir && Configuration.CnfrmNEDirDel);
            BOOL testFindNextErr = TRUE;
            WIN32_FIND_DATA f;                   // legacy-shaped view (attributes/times/sizes, no names)
            char nameU8[SAL_FIND_NAME_U8];       // UTF-8 of cFileName
            char dosNameU8[SAL_FIND_DOSNAME_U8]; // UTF-8 of cAlternateFileName
            do
            {
                SalConvertFindDataW(&fW, &f, nameU8, sizeof(nameU8), dosNameU8, sizeof(dosNameU8));
                if (nameU8[0] == '.' &&
                        (nameU8[1] == 0 || (nameU8[1] == '.' && nameU8[2] == 0)) ||
                    nameU8[0] == 0)
                    continue; // "." and ".." plus empty names (would lead to infinite recursion)

                if (askDirDelete)
                {
                    int res = IDCANCEL; // low memory: nothing is deleted without the question
                    if (text.Printf(LoadStrU8(IDS_NONEMPTYDIRDELCONFIRM), sourcePath))
                    {
                        res = SalMessageBox(MainWindow->HWindow, text.Get(), LoadStrU8(IDS_QUESTION),
                                            MB_YESNOCANCEL | MB_ICONQUESTION);
                        UpdateWindow(MainWindow->HWindow);
                    }
                    else
                        TRACE_E(LOW_MEMORY);
                    delDirectoryReturn = (res != IDCANCEL); // if CANCEL was not chosen, we continue
                    delDirectory = (res == IDYES);
                    if (!delDirectory)
                    {
                        testFindNextErr = FALSE;
                        break;
                    }
                    askDirDelete = FALSE;
                }
                //---  does anyone want to interrupt script building?
                if (GetTickCount() - LastTickCount > BS_TIMEOUT)
                {
                    if (UserWantsToCancelSafeWaitWindow())
                    {
                        MSG msg; // discard the buffered ESC
                        while (PeekMessage(&msg, NULL, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE))
                            ;
                        int topIndex = ListBox->GetTopIndex();
                        int focusIndex = GetCaretIndex();
                        RefreshListBox(-1, topIndex, focusIndex, FALSE, FALSE);
                        int res = SalMessageBox(HWindow, LoadStrU8(IDS_CANCELOPERATION),
                                                LoadStrU8(IDS_QUESTION), MB_YESNO | MB_ICONQUESTION);
                        UpdateWindow(MainWindow->HWindow);
                        if (res == IDYES)
                            goto BUILD_ERROR;
                    }

                    LastTickCount = GetTickCount();
                }

                //---  build a directory or file
                if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    if (!BuildScriptDir(script, copyMoveDirIsLink ? atCopy : type, sourcePath, sourcePathSupADS, targetPath,
                                        targetPathState, targetPathSupADS, targetPathIsFAT32,
                                        NULL, nameU8,
                                        dosNameU8[0] != 0 ? dosNameU8 : NULL,
                                        attrsData, NULL, f.dwFileAttributes, chCaseData, FALSE,
                                        onlySize, fastDirectoryMove, filterCriteria, &canDelDirAfterMove,
                                        &f.ftLastWriteTime, srcAndTgtPathsFlags))
                    {
                    BUILD_ERROR:
                        SalFindClose(search);
                        *sourceEnd = 0; // restoring sourcePath
                        if (targetEnd != NULL)
                            *targetEnd = 0; // restoring targetPath
                        return FALSE;
                    }
                }
                else
                {
                    // filterCriteria->AgreeMasksAndAdvanced(&f) inlined here: the name must be
                    // matched against the UTF-8 buffer (the legacy view has empty name fields)
                    BOOL agree = filterCriteria == NULL;
                    if (!agree)
                    {
                        agree = !filterCriteria->UseMasks || filterCriteria->Masks.AgreeMasks(nameU8, NULL);
                        if (agree && filterCriteria->UseAdvanced)
                        {
                            CQuadWord size(f.nFileSizeLow, f.nFileSizeHigh);
                            agree = filterCriteria->Advanced.Test(f.dwFileAttributes, &size, &f.ftLastWriteTime);
                        }
                    }
                    if (agree)
                    {
                        if (!BuildScriptFile(script, copyMoveDirIsLink ? atCopy : type, sourcePath, sourcePathSupADS, targetPath,
                                             targetPathState, targetPathSupADS, targetPathIsFAT32,
                                             NULL, nameU8,
                                             dosNameU8[0] != 0 ? dosNameU8 : NULL,
                                             CQuadWord(f.nFileSizeLow, f.nFileSizeHigh), attrsData, NULL,
                                             f.dwFileAttributes, chCaseData, onlySize, &f.ftLastWriteTime,
                                             srcAndTgtPathsFlags))
                            goto BUILD_ERROR;
                    }
                    else
                        canDelDirAfterMove = FALSE; // not everything is being moved (filter skipped something); the source directory cannot be deleted (it would not be empty)
                }
            } while (SalFindNextFile(search, &fW));
            DWORD err = GetLastError();
            SalFindClose(search);

            *sourceEnd = 0; // restoring sourcePath
            if (targetEnd != NULL)
                *targetEnd = 0; // restoring targetPath

            if (testFindNextErr && err != ERROR_NO_MORE_FILES)
            {
                text.Printf(LoadStrU8(IDS_CANNOTREADDIR), sourcePath, GetErrorText(err));
                BOOL skip = TRUE;
                if (!ErrListDirSkipAll)
                {
                    MSGBOXEX_PARAMS params;
                    memset(&params, 0, sizeof(params));
                    params.HParent = MainWindow->HWindow;
                    params.Flags = MB_YESNOCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_DEFBUTTON3 | MSGBOXEX_SILENT;
                    params.Caption = LoadStrU8(IDS_ERRORTITLE);
                    params.Text = SalBuiltMsgText(text);
                    char aliasBtnNames[200];
                    /* used by export_mnu.py script that generates salmenu.mnu for the Translator
                       we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MSGBOXBTN_SKIP
  {MNTT_IT, IDS_MSGBOXBTN_SKIPALL
  {MNTT_PE, 0
};
*/
                    sprintf(aliasBtnNames, "%d\t%s\t%d\t%s",
                            DIALOG_YES, LoadStrU8(IDS_MSGBOXBTN_SKIP),
                            DIALOG_NO, LoadStrU8(IDS_MSGBOXBTN_SKIPALL));
                    params.AliasBtnNames = aliasBtnNames;
                    int msgRes = SalMessageBoxEx(&params);
                    if (msgRes != DIALOG_YES /* Skip */ && msgRes != DIALOG_NO /* Skip All */)
                        skip = FALSE;
                    if (msgRes == DIALOG_NO /* Skip All */)
                        ErrListDirSkipAll = TRUE;
                }
                if (!skip)
                    return FALSE;
                UpdateWindow(MainWindow->HWindow);
            }
        }
    }
    else
    {
        *sourceEnd = 0; // restoring sourcePath
        if (targetEnd != NULL)
            *targetEnd = 0; // restoring targetPath
    }
    //---  change-case: rename only after operations inside are complete
    if (type == atChangeCase)
    {
        op.Opcode = ocMoveDir;
        op.OpFlags = 0; // case change = rename; we'll report invalid names (not just tolerate existing ones)
        op.Size = MOVE_DIR_SIZE;
        op.Attr = sourceDirAttr;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, dirName, NULL, &skip,
                                       &ErrTooLongDirNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        if ((op.TargetName = BuildName(sourcePath, dirName)) == NULL) // overly long name not a concern here, previous condition would handle it
        {
            free(op.SourceName);
            return FALSE;
        }
        int offset = (int)strlen(op.SourceName) - (int)strlen(dirName);
        AlterFileName(op.TargetName + offset, op.SourceName + offset, -1,
                      chCaseData->FileNameFormat, chCaseData->Change, TRUE);
        BOOL sameName = strcmp(op.SourceName + offset, op.TargetName + offset) == 0;
        if (!sameName)
            script->Add(op);
        if (sameName || !script->IsGood())
        {
            free(op.SourceName);
            free(op.TargetName);
            if (!sameName)
            {
                script->ResetState();
                return FALSE;
            }
        }
    }
    // if this directory contains a skipped item, the parent directory cannot be deleted
    // if it's just a link to a directory, delete it regardless of remaining content
    if (!copyMoveDirIsLink && canDelUpperDirAfterMove != NULL && !canDelDirAfterMove)
        *canDelUpperDirAfterMove = FALSE;
    // if nothing inside the directory was copied or moved and we are transferring only files,
    // cancel creation of the directory (an unnecessary empty directory). If it was a link to a directory,
    // this rule does not apply (it's a link, not a real directory)
    if (!copyMoveDirIsLink && (type == atCopy || type == atMove) && filterCriteria != NULL &&
        filterCriteria->SkipEmptyDirs && createDirIndex >= 0 &&
        createDirIndex == script->Count - 1)
    {
        free(script->At(createDirIndex).SourceName);
        free(script->At(createDirIndex).TargetName);
        script->Delete(createDirIndex);
        if (!script->IsGood())
            script->ResetState();
        script->TotalFileSize -= dirStreamsSize; // feature 539: its streams are not copied either
        script->OccupiedSpace -= dirStreamsOccupied;
        // if this directory is being skipped, the parent directory cannot be deleted
        if (canDelUpperDirAfterMove != NULL)
            *canDelUpperDirAfterMove = FALSE;
    }
    else
    {
        // if directory's time&date should be preserved, store an operation to set the directory's time&date
        // (can be done only after finishing writing subdirectories and files into this directory)
        if ((type == atCopy || type == atMove) &&
            filterCriteria != NULL && filterCriteria->PreserveDirTime &&
            createDirIndex >= 0 && createDirIndex < script->Count)
        {
            op.Opcode = ocCopyDirTime;
            op.OpFlags = 0;
            op.Size = CHATTRS_FILE_SIZE;
            op.SourceName = sourceDirTime != NULL ? (char*)(DWORD_PTR)sourceDirTime->dwLowDateTime : NULL;
            op.TargetName = DupStr(script->At(createDirIndex).TargetName);
            if (op.TargetName == NULL)
                return FALSE;
            op.Attr = sourceDirTime != NULL ? sourceDirTime->dwHighDateTime : 0;

            script->Add(op);
            if (!script->IsGood())
            {
                script->ResetState();
                return FALSE;
            }
        }

        // if we need to delete the directory or a link to it at sourcePath + dirName (delete and move)
        if (copyMoveDirIsLink && type == atMove ||                                          // for a link canDelDirAfterMove is irrelevant (a link can always be removed)
            !copyMoveDirIsLink && type == atMove && canDelDirAfterMove || type == atDelete) // delete the source directory or the link to the directory
        {
            if (type == atDelete && !delDirectory)
                return delDirectoryReturn; // CANCEL / NO

            op.Opcode = copyMoveDirIsLink && type == atMove ? ocDeleteDirLink : ocDeleteDir;
            op.OpFlags = 0;
            op.Size = copyMoveDirIsLink && type == atMove ? DELETE_DIRLINK_SIZE : DELETE_DIR_SIZE;
            op.Attr = sourceDirAttr;
            BOOL skip;
            BOOL skipTooLongSrcNameErr = FALSE;
            if ((op.SourceName = BuildName(sourcePath, dirName, NULL, &skip,
                                           &ErrTooLongDirNameSkipAll, sourcePath)) == NULL)
            {
                if (skip)
                    skipTooLongSrcNameErr = TRUE; // we also want to add a flag to skip directory creation
                else
                    return FALSE;
            }
            if (!skipTooLongSrcNameErr)
            {
                op.TargetName = NULL;
                script->Add(op);
                if (!script->IsGood())
                {
                    script->ResetState();
                    free(op.SourceName);
                    return FALSE;
                }
            }
        }

        // if necessary, store a flag to skip directory creation
        if (type == atCopy || type == atMove)
        {
            op.Opcode = ocLabelForSkipOfCreateDir;
            op.OpFlags = 0;
            op.Size.SetUI64(0);
            CQuadWord dirSize = script->TotalFileSize - dirStartTotalFileSize;
            op.SourceName = (char*)(DWORD_PTR)dirSize.LoDWord;
            op.TargetName = (char*)(DWORD_PTR)dirSize.HiDWord;
            op.Attr = createDirIndex;

            script->Add(op);
            if (!script->IsGood())
            {
                script->ResetState();
                return FALSE;
            }
        }
    }
    return TRUE;
}

BOOL GetLinkTgtFileSize(HWND parent, const char* fileName, COperation* op, CQuadWord* size,
                        BOOL* cancel, BOOL* ignoreAll)
{
    *cancel = FALSE;
    if (fileName == NULL)
        fileName = op->SourceName;

READLINKTGTSIZE_AGAIN:

    DWORD err;
    if (SalGetFileSize2(fileName, *size, &err))
        return TRUE;
    else
    {
        int res;
        if (*ignoreAll)
            res = IDB_IGNORE;
        else
        {
            res = (int)CErrorReadingADSDlg(parent, fileName, GetErrorText(err),
                                           LoadStrU8(IDS_ERRORGETTINGLINKTGTSIZE))
                      .Execute();
        }
        switch (res)
        {
        case IDRETRY:
            goto READLINKTGTSIZE_AGAIN;

        case IDB_IGNOREALL:
            *ignoreAll = TRUE; // intentional fallthrough
        case IDB_IGNORE:
            break;

        default: // the question could not be opened
        case IDCANCEL:
        {
            if (op != NULL)
            {
                free(op->SourceName);
                if (op->TargetName != NULL)
                    free(op->TargetName);
            }
            *cancel = TRUE;
            break;
        }
        }
        return FALSE;
    }
}

BOOL CFilesWindow::BuildScriptFile(COperations* script, CActionType type, char* sourcePath,
                                   BOOL sourcePathSupADS, char* targetPath,
                                   CTargetPathState targetPathState, BOOL targetPathSupADS,
                                   BOOL targetPathIsFAT32, char* mask, char* fileName,
                                   char* fileDOSName, const CQuadWord& fileSize,
                                   CAttrsData* attrsData, char* mapName, DWORD sourceFileAttr,
                                   CChangeCaseData* chCaseData, BOOL onlySize,
                                   FILETIME* fileLastWriteTime, DWORD srcAndTgtPathsFlags)
{
    SLOW_CALL_STACK_MESSAGE14("CFilesWindow::BuildScriptFile(, %d, %s, %d, %s, %d, %d, %d, %s, %s, , , , %s, 0x%X, , %d, , 0x%X)",
                              type, sourcePath, sourcePathSupADS, targetPath, targetPathState, targetPathSupADS,
                              targetPathIsFAT32, mask, fileName, mapName, sourceFileAttr, onlySize, srcAndTgtPathsFlags);

    script->FilesCount++;
    CQuadWord fileSizeLoc = fileSize;
    CSalHeapString message; // with whole paths
    COperation op;
    switch (type)
    {
    case atCopy:
    case atMove:
    {
        op.Opcode = (type == atCopy) ? ocCopyFile : ocMoveFile;
        op.FileSize = fileSizeLoc;
        op.OpFlags = srcAndTgtPathsFlags;
        if (!script->CopyAttrs && // when copying attributes, the heuristic for setting the Encrypted attribute is skipped
            ((sourceFileAttr & FILE_ATTRIBUTE_ENCRYPTED) || targetPathState == tpsEncryptedExisting ||
             targetPathState == tpsEncryptedNotExisting))
        {
            op.OpFlags |= OPFL_AS_ENCRYPTED; // if a rename (move within the same volume) is enough, we clear this flag again
            if (type == atMove && !script->ShowStatus)
                script->ShowStatus = TRUE; // move with the encrypted attribute set is done via copy, so we need to show status
        }
        op.Attr = sourceFileAttr;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, fileName, fileDOSName, &skip,
                                       &ErrTooLongNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        if (targetPathIsFAT32 && fileSizeLoc > CQuadWord(0xFFFFFFFF /* 4GB minus 1 Byte */, 0))
        { // file too large for FAT32 (warn the user that the operation will likely fail)

        FAT_TOO_BIG_FILE:

            int msgRes = DIALOG_YES /* Skip */;
            if (!ErrTooBigFileFAT32SkipAll)
            {
                message.Printf(LoadStrU8(IDS_FILEISTOOBIGFORFAT32), op.SourceName); // UTF-8 template: the composed text is UTF-8 (feature 127)
                MSGBOXEX_PARAMS params;
                memset(&params, 0, sizeof(params));
                params.HParent = MainWindow->HWindow;
                params.Flags = MB_YESNOCANCEL | MB_ICONEXCLAMATION | MSGBOXEX_SILENT;
                params.Caption = LoadStrU8(IDS_ERRORTITLE);
                params.Text = SalBuiltMsgText(message);
                char aliasBtnNames[200];
                /* used by export_mnu.py script that generates salmenu.mnu for the Translator
                   we let the msgbox buttons resolve hotkey collisions by simulating that it is a menu
MENU_TEMPLATE_ITEM MsgBoxButtons[] = 
{
  {MNTT_PB, 0
  {MNTT_IT, IDS_MSGBOXBTN_SKIP
  {MNTT_IT, IDS_MSGBOXBTN_SKIPALL
  {MNTT_PE, 0
};
*/
                sprintf(aliasBtnNames, "%d\t%s\t%d\t%s",
                        DIALOG_YES, LoadStrU8(IDS_MSGBOXBTN_SKIP),
                        DIALOG_NO, LoadStrU8(IDS_MSGBOXBTN_SKIPALL));
                params.AliasBtnNames = aliasBtnNames;
                msgRes = SalMessageBoxEx(&params);
                if (msgRes == DIALOG_NO /* Skip All */)
                    ErrTooBigFileFAT32SkipAll = TRUE;
            }
            free(op.SourceName);
            return (msgRes == DIALOG_YES /* Skip */ || msgRes == DIALOG_NO /* Skip All */);
        }
        // feature 141: it was 2 * MAX_PATH + 200 and a name of 240 to 255 CJK letters was cut at
        // 719 bytes (with the default mask by lstrcpyn, inside a letter). The buffer holds any name
        // a file system stores; what does not fit it (780 bytes = over 255 UTF-16 units), or what
        // the mask made longer than a file system's name, is refused by BuildName's
        // "too long name" question (Skip / Skip all / Focus) with the source name
        char finalName[SAL_FIND_NAME_U8];
        if (mapName == NULL)
        {
            // Petr: a bit of a hack: the *.* mask doesn't create a copy of the source name, which is a problem when copying
            // files with invalid names, e.g. "c   ..." + "*.*" = "c   ", so we help ourselves
            // by changing the mask to NULL = a simple textual copy of the name
            char* opMask = mask != NULL && strcmp(mask, "*.*") == 0 ? NULL : mask;
            BOOL nameTooLong = FALSE;
            MaskNameChecked(finalName, sizeof(finalName), fileName, opMask, &nameTooLong);
            if (!nameTooLong && opMask != NULL)
                nameTooLong = SalNameTooLongForFileSystemU8(finalName);
            if ((op.TargetName = BuildName(targetPath, nameTooLong ? fileName : finalName,
                                           NULL, &skip, &ErrTooLongTgtNameSkipAll, sourcePath,
                                           nameTooLong)) == NULL)
            {
                free(op.SourceName);
                return skip;
            }
        }
        else
        {
            if ((op.TargetName = BuildName(targetPath, mapName, NULL, &skip,
                                           &ErrTooLongTgtNameSkipAll, sourcePath)) == NULL)
            {
                free(op.SourceName);
                return skip;
            }
        }
        // feature 542: a file named 'dot.' or 'gap ' keeps its name (a name the program made from it -
        // "Copy of ..." - its ending); a new name with such an ending is refused by the worker
        if (mapName == NULL ? strcmp(SalPathFindFileName(op.TargetName), fileName) == 0
                            : SalNameEndingKept(fileName, op.TargetName))
        {
            op.OpFlags |= OPFL_IGNORE_INVALID_NAME;
        }
        // feature 092: a copy onto the same file is recognised by the file system's rule; the
        // move keeps strcmp (the same name in another case is a rename)
        // feature 195: in a case-sensitive folder the name in another case is another name - the
        // copy is refused only when the target is the source (or cannot be told apart from it)
        if (type == atMove && strcmp(op.SourceName, op.TargetName) == 0 ||
            type == atCopy && SalNameEqualOrdinalCI(op.SourceName, -1, op.TargetName, -1) &&
                !CopyTargetIsAnotherName(op.SourceName, op.TargetName))
        {
            free(op.SourceName);
            free(op.TargetName);
            if (type == atMove) // moving where it already is ...
            {
                SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_CANNOTMOVEFILETOITSELF),
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            else
            {
                SalMessageBox(MainWindow->HWindow, LoadStrU8(IDS_CANNOTCOPYFILETOITSELF),
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            return FALSE;
        }
        // if a rename (within the same volume) is enough, remove the OPFL_AS_ENCRYPTED flag again
        if (op.Opcode == ocMoveFile && (op.OpFlags & OPFL_AS_ENCRYPTED) &&
            (sourceFileAttr & FILE_ATTRIBUTE_ENCRYPTED) &&
            !script->SameRootButDiffVolume && HasTheSameRootPath(sourcePath, targetPath))
        {
            op.OpFlags &= ~OPFL_AS_ENCRYPTED;
        }
        if (type == atCopy || op.Opcode == ocMoveFile && (op.OpFlags & OPFL_AS_ENCRYPTED) ||
            script->SameRootButDiffVolume || !HasTheSameRootPath(sourcePath, targetPath))
        {
            // if the path ends with a space/period, it is invalid and we must not perform the copy,
            // CreateFile trims spaces/periods, potentially resulting in copying a different file or to a different name
            // (feature 542: an existing file with such a name is copied under its own name)
            BOOL invalidSrcName = FileNameIsInvalid(op.SourceName, TRUE, TRUE);

            // optimization "overwrite older" for copying from a slow network to a fast local disk
            // (reading file times over a slow network is much faster when the directory
            // listing is read sequentially instead of querying each file individually)
            if (!invalidSrcName && (srcAndTgtPathsFlags & OPFL_TGTPATH_IS_NET) == 0 && script->OverwriteOlder && fileLastWriteTime != NULL)
            {
                BOOL invalidTgtName = FileNameIsInvalid(op.TargetName, TRUE, (op.OpFlags & OPFL_IGNORE_INVALID_NAME) != 0);
                if (!invalidTgtName)
                {
                    HANDLE find;
                    WIN32_FIND_DATAW dataOut;
                    find = SalFindFirstFile(op.TargetName, &dataOut);
                    if (find != INVALID_HANDLE_VALUE)
                    {
                        SalFindClose(find);

                        char tgtNameU8[SAL_FIND_NAME_U8];
                        SalConvertFindDataW(&dataOut, NULL, tgtNameU8, sizeof(tgtNameU8), NULL, 0);
                        const char* tgtName = SalPathFindFileName(op.TargetName);
                        // feature 092: found by its long name - the file system's identity rule (twin of DoCopyFile)
                        if (SalNameEqualOrdinalCI(tgtName, -1, tgtNameU8, -1) &&        // if it's not just a DOS-name match (that would change the DOS-name instead of overwriting)
                            (dataOut.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) // if it's not a directory (overwrite older cannot handle directories)
                        {
                            // truncate timestamps to seconds (different FSs store timestamps with different precision, so there were "differences" even between "identical" times)
                            FILETIME roundedInTime;
                            *(unsigned __int64*)&roundedInTime = *(unsigned __int64*)fileLastWriteTime - (*(unsigned __int64*)fileLastWriteTime % 10000000);
                            *(unsigned __int64*)&dataOut.ftLastWriteTime = *(unsigned __int64*)&dataOut.ftLastWriteTime - (*(unsigned __int64*)&dataOut.ftLastWriteTime % 10000000);

                            if (CompareFileTime(&roundedInTime, &dataOut.ftLastWriteTime) <= 0) // source file is not newer than the target one - skip the copy operation
                            {
                                free(op.SourceName);
                                free(op.TargetName);
                                return TRUE;
                            }
                            op.OpFlags |= OPFL_OVERWROLDERALRTESTED;
                        }
                    }
                }
            }

            // links: fileSizeLoc == 0, the file size must be obtained later via GetLinkTgtFileSize()
            if ((sourceFileAttr & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            {
                BOOL cancel;
                CQuadWord size;
                if (GetLinkTgtFileSize(HWindow, NULL, &op, &size, &cancel, &ErrGetFileSizeOfLnkTgtIgnAll))
                {
                    fileSizeLoc = size;
                    op.FileSize = fileSizeLoc;

                    // we have a new file size, we need to handle this again:
                    // file too large for FAT32 (warn the user the operation will likely fail)
                    if (targetPathIsFAT32 && fileSizeLoc > CQuadWord(0xFFFFFFFF /* 4GB minus 1 Byte */, 0))
                    {
                        free(op.TargetName);
                        op.TargetName = NULL;

                        goto FAT_TOO_BIG_FILE;
                    }
                }
                if (cancel)
                    return FALSE;
            }

            if (fileSizeLoc >= COPY_MIN_FILE_SIZE)
                op.Size = fileSizeLoc;
            else
                op.Size = COPY_MIN_FILE_SIZE; // zero/small files take at least as long as files of size COPY_MIN_FILE_SIZE

            if (sourcePathSupADS &&                       // if there's a chance that ADS will be found and
                (targetPathSupADS || !ConfirmADSLossAll)) // if ADS should not be ignored
            {
                CQuadWord adsSize;
                CQuadWord adsOccupiedSpace;
                DWORD adsWinError;
                BOOL onlyDiscardableStreams;

            READFILEADS_AGAIN:

                if (!invalidSrcName &&
                    CheckFileOrDirADS(op.SourceName, FALSE, &adsSize, NULL, NULL, NULL, &adsWinError,
                                      script->BytesPerCluster, &adsOccupiedSpace,
                                      &onlyDiscardableStreams))
                { // the source file has ADS, they must be copied to the target file
                    if (targetPathSupADS)
                    {
                        op.OpFlags |= OPFL_COPY_ADS;
                        op.Size += adsSize;
                        script->OccupiedSpace += adsOccupiedSpace;
                        script->TotalFileSize += adsSize;
                    }
                    else // copying to a non-NTFS filesystem (prompt about discarding ADS)
                    {
                        int res;
                        if (ConfirmADSLossAll || onlyDiscardableStreams)
                            res = IDYES;
                        else
                        {
                            if (ConfirmADSLossSkipAll)
                                res = IDB_SKIP;
                            else
                            {
                                CSalHeapString streamNames;
                                if (!GetADSStreamsNames(streamNames, op.SourceName, FALSE))
                                    res = IDYES;
                                else
                                {
                                    res = (int)CConfirmADSLossDlg(HWindow, TRUE, op.SourceName, streamNames.Text(), type == atMove).Execute();
                                }
                            }
                        }
                        switch (res)
                        {
                        case IDB_ALL:
                            ConfirmADSLossAll = TRUE; // intentional fallthrough
                        case IDYES:
                            break; // we will ignore ADS, so they won't be copied/moved (and will be completely lost)

                        case IDB_SKIPALL:
                            ConfirmADSLossSkipAll = TRUE; // intentional fallthrough
                        case IDB_SKIP:
                        {
                            free(op.SourceName);
                            free(op.TargetName);
                            return TRUE;
                        }

                        case IDCANCEL:
                        default: // the question could not be opened: never go on without an answer (feature 526)
                        {
                            free(op.SourceName);
                            free(op.TargetName);
                            return FALSE;
                        }
                        }
                    }
                }
                else // an error occurred or no ADS
                {
                    if (invalidSrcName ||
                        adsWinError != NO_ERROR &&                                                                           // an error occurred
                            (adsWinError != ERROR_INVALID_FUNCTION || StrNICmp(op.SourceName, "\\\\tsclient\\", 11) != 0) && // paths to local disks in Terminal Server do not support ADS listing (even though ADS is otherwise supported, irony of ironies)
                            (adsWinError != ERROR_INVALID_PARAMETER && adsWinError != ERROR_NO_MORE_ITEMS ||
                             (srcAndTgtPathsFlags & OPFL_SRCPATH_IS_NET) == 0)) // mounted FAT/FAT32 disk cannot be detected on a network drive (e.g. \petr\f\drive_c) plus a Novell NetWare volume browsed via NDS - we think it is NTFS and thus try to read ADS, which reports this error
                    {
                        // firstly, we try whether an error occurs even during opening the file - such an error
                        // the user understands it more easily, so we show it preferentially (before the ADS read error)
                        HANDLE in;
                        if (!invalidSrcName)
                        {
                            in = SalCreateFile(op.SourceName, GENERIC_READ,
                                               FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                               OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
                        }
                        else
                        {
                            in = INVALID_HANDLE_VALUE;
                        }
                        if (!invalidSrcName && in != INVALID_HANDLE_VALUE) // opening the file succeeded, report an ADS error
                        {
                            HANDLES(CloseHandle(in));

                            int res;
                            if (ErrReadingADSIgnoreAll)
                                res = IDB_IGNORE;
                            else
                            {
                                res = (int)CErrorReadingADSDlg(HWindow, op.SourceName, GetErrorText(adsWinError)).Execute();
                            }
                            switch (res)
                            {
                            case IDRETRY:
                                goto READFILEADS_AGAIN;

                            case IDB_IGNOREALL:
                                ErrReadingADSIgnoreAll = TRUE; // intentional fallthrough
                            case IDB_IGNORE:
                                break;

                            default: // the question could not be opened
                            case IDCANCEL:
                            {
                                free(op.SourceName);
                                free(op.TargetName);
                                return FALSE;
                            }
                            }
                        }
                        else // report a file open error
                        {
                            DWORD err = GetLastError();
                            if (invalidSrcName)
                                err = ERROR_INVALID_NAME;
                            int res;
                            if (ErrFileSkipAll)
                                res = IDB_SKIP;
                            else
                            {
                                res = (int)CFileErrorDlg(HWindow, LoadStrU8(IDS_ERROROPENINGFILE), op.SourceName,
                                                         GetErrorText(err))
                                          .Execute();
                            }
                            switch (res)
                            {
                            case IDRETRY:
                                goto READFILEADS_AGAIN;

                            case IDB_SKIPALL:
                                ErrFileSkipAll = TRUE; // intentional fallthrough
                            case IDB_SKIP:
                            {
                                free(op.SourceName);
                                free(op.TargetName);
                                return TRUE;
                            }

                            case IDCANCEL:
                            {
                                free(op.SourceName);
                                free(op.TargetName);
                                return FALSE;
                            }
                            }
                        }
                    }
                }
            }

            if (script->BytesPerCluster == 0)
                TRACE_E("How is it possible that script->BytesPerCluster is not yet set???");
            else
            {
                script->OccupiedSpace += fileSizeLoc - ((fileSizeLoc - CQuadWord(1, 0)) % CQuadWord(script->BytesPerCluster, 0)) +
                                         CQuadWord(script->BytesPerCluster - 1, 0);
            }
            script->TotalFileSize += fileSizeLoc;
        }
        else
        {
            op.Size = MOVE_FILE_SIZE;
            if (!script->FastMoveUsed)
                script->FastMoveUsed = TRUE;
        }

        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            free(op.TargetName);
            return FALSE;
        }
        else
            return TRUE;
    }

    case atDelete:
    {
        op.Opcode = ocDeleteFile;
        op.OpFlags = 0;
        op.Size = DELETE_FILE_SIZE;
        op.Attr = sourceFileAttr;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, fileName, fileDOSName, &skip,
                                       &ErrTooLongNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        op.TargetName = NULL;
        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            return FALSE;
        }
        else
            return TRUE;
    }

    case atCountSize:
    {
        if (script->BytesPerCluster == 0) // no space-estimate risk
        {
            DWORD d1, d2, d3, d4;
            if (MyGetDiskFreeSpace(sourcePath, &d1, &d2, &d3, &d4))
                script->BytesPerCluster = d1 * d2;
        }

        CSalHeapString name; // the whole path; built only for a file whose size is asked for (this runs for every file)
        CQuadWord s;
        DWORD err = NO_ERROR;
        if (FileBasedCompression && !onlySize &&                                         // if compression is even possible
            (sourceFileAttr & (FILE_ATTRIBUTE_COMPRESSED | FILE_ATTRIBUTE_SPARSE_FILE))) // if the file is compressed or sparse (sparse file)
        {
            // feature 519: the wide call on the whole path - the code-page one failed on any name
            // outside the code page and on a long path; its retry through the 8.3 name is not needed
            // (and helped only where 8.3 names exist)
            int l = (int)strlen(sourcePath);
            if (name.Printf("%s%s%s", sourcePath, l > 0 && sourcePath[l - 1] == '\\' ? "" : "\\", fileName))
            {
                s.LoDWord = SalGetCompressedFileSize(name.Get(), &s.HiDWord);
                err = GetLastError();
            }
            else
            {
                s.LoDWord = 0xFFFFFFFF; // low memory: reported below as any other failure
                err = ERROR_NOT_ENOUGH_MEMORY;
            }
        }
        else
        {
            s = fileSizeLoc;
        }
        if (s.LoDWord == 0xFFFFFFFF && err != NO_ERROR)
        {
            if (!script->SkipAllCountSizeErrors)
            {
                message.Printf(LoadStrU8(IDS_GETCOMPRFILESIZEERROR), name.Get() != NULL ? name.Get() : fileName, GetErrorText(err));
                script->SkipAllCountSizeErrors = SalMessageBox(HWindow, SalBuiltMsgText(message), LoadStrU8(IDS_ERRORTITLE),
                                                               MB_YESNO | MB_ICONEXCLAMATION) == IDYES;
                UpdateWindow(MainWindow->HWindow);
            }
            s = fileSizeLoc; // cannot determine compressed size, we settle for the normal size
        }

        script->Sizes.Add(fileSizeLoc); // the output dialog is prepared for the case when this array is in an error state
        script->TotalSize += fileSizeLoc;
        if (script->BytesPerCluster != 0)
        {
            script->OccupiedSpace += s - ((s - CQuadWord(1, 0)) % CQuadWord(script->BytesPerCluster, 0)) +
                                     CQuadWord(script->BytesPerCluster - 1, 0);
        }
        else
        {
            script->OccupiedSpace += s;
        }
        script->TotalFileSize += s;
        script->CompressedSize += s;

        return TRUE;
    }

    case atRecursiveConvert:
    case atConvert:
    {
        op.Opcode = ocConvert;
        op.OpFlags = 0;
        op.Attr = sourceFileAttr;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, fileName, NULL, &skip,
                                       &ErrTooLongNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        op.TargetName = NULL;

        // links: fileSizeLoc == 0, the file size must be obtained later via GetLinkTgtFileSize()
        if ((sourceFileAttr & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        {
            BOOL cancel;
            CQuadWord size;
            if (GetLinkTgtFileSize(HWindow, NULL, &op, &size, &cancel, &ErrGetFileSizeOfLnkTgtIgnAll))
                fileSizeLoc = size;
            if (cancel)
                return FALSE;
        }

        if (fileSizeLoc >= CONVERT_MIN_FILE_SIZE)
            op.Size = fileSizeLoc;
        else
            op.Size = CONVERT_MIN_FILE_SIZE; // zero/small files take at least as long as files of size CONVERT_MIN_FILE_SIZE
        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            return FALSE;
        }
        else
            return TRUE;
    }

    case atChangeAttrs:
    {
        op.Opcode = ocChangeAttrs;
        op.OpFlags = 0;
        op.Attr = sourceFileAttr;
        // compression: zero/small files take at least as long as files of size COMPRESS_ENCRYPT_MIN_FILE_SIZE
        op.Size = (attrsData->ChangeCompression || attrsData->ChangeEncryption) ? max(fileSizeLoc, COMPRESS_ENCRYPT_MIN_FILE_SIZE) : CHATTRS_FILE_SIZE;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, fileName, NULL, &skip,
                                       &ErrTooLongNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        op.TargetName = (char*)(DWORD_PTR)((SalGetFileAttributes(op.SourceName) & attrsData->AttrAnd) | attrsData->AttrOr);
        script->Add(op);
        if (!script->IsGood())
        {
            script->ResetState();
            free(op.SourceName);
            return FALSE;
        }
        else
            return TRUE;
    }

    case atChangeCase:
    {
        op.Opcode = ocMoveFile;
        op.FileSize = fileSizeLoc;
        op.OpFlags = 0;
        op.Size = MOVE_FILE_SIZE;
        op.Attr = sourceFileAttr;
        BOOL skip;
        if ((op.SourceName = BuildName(sourcePath, fileName, NULL, &skip,
                                       &ErrTooLongNameSkipAll, sourcePath)) == NULL)
        {
            return skip;
        }
        if ((op.TargetName = BuildName(sourcePath, fileName)) == NULL) // if the name is too long, it will manifest already at this earlier condition
        {
            free(op.SourceName);
            return FALSE;
        }
        int offset = (int)strlen(op.SourceName) - (int)strlen(fileName);
        AlterFileName(op.TargetName + offset, op.SourceName + offset, -1,
                      chCaseData->FileNameFormat, chCaseData->Change, FALSE);
        BOOL sameName = strcmp(op.SourceName + offset, op.TargetName + offset) == 0;
        if (!sameName)
            script->Add(op);
        if (sameName || !script->IsGood())
        {
            free(op.SourceName);
            free(op.TargetName);
            if (!script->IsGood())
                script->ResetState();
            return sameName;
        }
        else
            return TRUE;
    }
    }
    return FALSE; // cannot do anything else
}

void CFilesWindow::CalculateDirSizes()
{
    CALL_STACK_MESSAGE1("CFilesWindow::CalculateDirSizes()");
    if (Is(ptDisk))
    {
        FilesAction(atCountSize, MainWindow->GetNonActivePanel(), 2);
    }
    else
    {
        if (Is(ptZIPArchive))
        {
            CalculateOccupiedZIPSpace(2);
        }
    }
}

// feature 108: the panel's path inside the archive as the archive's listing stores it. The panel
// keeps the path as it was typed (Change Directory, the command line, a hot path), and the listing
// finds a folder by the archive's rule - so "arc.zip\DIR" shows the stored folder "Dir". An edited
// member was identified by the typed spelling: opened once through "DIR" and once through "Dir" it got
// two temporary copies, both packed back - the second pack replaced the first edit. A component is
// replaced by the name the listing stores when the two are the same name by the file system's rule
// (they differ in case only); a component the listing does not give back (low memory), or one it
// matched only through the code-page byte fold (two different folders the listing merges - a defect
// of its own, NEXT-WORK item 5), stays as typed - the behaviour before. The listing's rule (byte fold
// or case-sensitive) never matches names of different byte lengths, so the copy is in place.
BOOL GetZIPPathAsStored108(CSalamanderDirectory* archiveDir, const char* zipPath, CSalHeapString& stored)
{
    if (!stored.Copy(zipPath))
        return FALSE;
    char* path = stored.Get();
    if (archiveDir == NULL)
        return TRUE;
    char* start = path;
    if (*start == '\\')
        start++;
    char* comp = start;
    while (*comp != 0)
    {
        char* end = comp;
        while (*end != 0 && *end != '\\')
            end++;
        char saved = *end;
        *end = 0; // 'path' is now the folder up to this component
        const CFileData* dir = archiveDir->GetUpperDir(path);
        if (dir != NULL && dir->Name != NULL &&
            SalArcTakeStoredSpelling(dir->Name, (int)dir->NameLen, comp, (int)(end - comp)))
        {
            memcpy(comp, dir->Name, dir->NameLen);
        }
        *end = saved;
        if (saved == 0)
            break;
        comp = end + 1;
    }
    return TRUE;
}

void CFilesWindow::ExecuteFromArchive(int index, BOOL edit, HWND editWithMenuParent,
                                      const POINT* editWithMenuPoint)
{
    CALL_STACK_MESSAGE3("CFilesWindow::ExecuteFromArchive(%d, %d)", index, edit);
    if (CheckPath(TRUE) != ERROR_SUCCESS)
        return;

    // check if we can pack into the archive (editing files from the archive is possible, otherwise we warn the user)
    if (edit)
    {
        int format = PackerFormatConfig.PackIsArchive(GetZIPArchive());
        if (format != 0) // "always-true" - we found a supported archive
        {
            if (!PackerFormatConfig.CanPack(format - 1)) // no Edit? (feature 084: or its packer program is missing)
            {
                if (SalMessageBox(HWindow, LoadStrU8(IDS_EDITPACKNOTSUPPORTED),
                                  LoadStrU8(IDS_QUESTION), MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                {
                    return; // action aborted (user does not want to edit if the archive cannot be updated)
                }
            }
        }
    }

    //---  get the full long name
    CSalHeapString dcFileNameBuf; // ZIP: name for disk cache (feature 095: was char[2 * MAX_PATH])
    CFileData* f = &Files->At(index - Dirs->Count);

    // feature 153: the member as listed and the archive file as it is, before anything is extracted
    // (an archive changed between this look and the extraction only makes a needless mark later)
    CFileTimeStampsArcStamp arcStamp;
    memset(&arcStamp, 0, sizeof(arcStamp));
    arcStamp.MemberKnown = TRUE;
    arcStamp.MemberTime = f->LastWrite;
    arcStamp.MemberSize = f->Size;
    arcStamp.ArchiveKnown = GetArchiveFileStamp153(GetZIPArchive(), arcStamp.ArchiveTime, arcStamp.ArchiveSize);

    if (!SalIsValidFileNameComponent(f->Name))
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_UNABLETOEDITINVFILES),
                      LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return;
    }

    int count = Dirs->Count + Files->Count;
    int j;
    for (j = 0; j < count; j++)
    {
        if (index != j) // do not compare the same item
        {
            CFileData* f2 = j < Dirs->Count ? &Dirs->At(j) : &Files->At(j - Dirs->Count);
            // feature 092: the file system's identity rule, not the code-page byte fold; no
            // byte-length guard in front of it - equal names need not have equal UTF-8 lengths
            if (SalNameEqualOrdinalCI(f->Name, f->NameLen, f2->Name, f2->NameLen))
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_UNABLETOEDITDUPFILES),
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
                return;
            }
        }
    }

    // feature 108: the member's folder as the listing stores it - the disk-cache name, the name handed
    // to the archiver and the folder the edit is packed back into (UnpackedAssocFiles) all use it, so
    // one member opened through two spellings of its folder is one temporary copy
    CSalHeapString zipPathBuf;
    if (!GetZIPPathAsStored108(GetArchiveDir(), GetZIPPath(), zipPathBuf))
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    const char* zipPath = zipPathBuf.Get();

    // feature 109: the archive's disk-cache key (one key exactly for one name by the file system's rule,
    // see GetArchiveCacheKey; the code-page lower case merged "ĥ.zip" with "Ĺ.zip" - F4 in the second
    // opened the first's copy and the update packed it into the second)
    if (!GetArchiveCacheKey(dcFileNameBuf, strlen(zipPath) + strlen(f->Name) + 3))
    {
        TRACE_E(LOW_MEMORY);
        return;
    }
    char* dcFileName = dcFileNameBuf.Get();
    size_t dcKeyLen = strlen(dcFileName); // the name inside the archive follows it + '\'
    SalPathAppend(dcFileName, zipPath, dcFileNameBuf.Size());
    SalPathAppend(dcFileName, f->Name, dcFileNameBuf.Size());
    // the name handed to the archiver (feature 095: this path used to drop the file name when the
    // whole cache name passed 520 bytes); feature 275: no own length limit any more - the listing
    // bounds the path, the cache's rule below judges the copy (as F3)
    const char* nameInArchive = dcFileName + dcKeyLen + 1;

    // disk-cache settings for the plugin (default values change only for plugins)
    char arcCacheTmpPath[MAX_PATH];
    arcCacheTmpPath[0] = 0;
    BOOL arcCacheOwnDelete = FALSE;
    BOOL arcCacheCacheCopies = TRUE;
    CPluginInterfaceAbstract* plugin = NULL; // != NULL if the plugin deletes files on its own
    int format = PackerFormatConfig.PackIsArchive(GetZIPArchive());
    if (format != 0) // found a supported archive
    {
        format--;
        int index2 = PackerFormatConfig.GetUnpackerIndex(format);
        if (index2 < 0) // view: is this internal handling (plug-in)?
        {
            CPluginData* data = Plugins.Get(-index2 - 1);
            if (data != NULL)
            {
                data->GetCacheInfo(arcCacheTmpPath, &arcCacheOwnDelete, &arcCacheCacheCopies);
                if (arcCacheOwnDelete)
                    plugin = data->GetPluginInterface()->GetInterface();
            }
        }
    }

    BOOL exists;
    CQuadWord fileSize = CQuadWord(-1, -1);
    FILETIME lastWrite;
    DWORD attr = -1;
    memset(&lastWrite, 0, sizeof(lastWrite));
    int errorCode;
    // feature 260: the copy's path is limited by the Windows path (UTF-16 units), not by MAX_PATH
    // bytes - F4 of a member of 90 CJK letters was "too long"; the copy keeps the member's whole name
    // (it is packed back under it), so a path that does not fit is refused, never shortened
    char* name = (char*)DiskCache.GetName(dcFileName, f->Name, &exists, FALSE,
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
    // split the full file name into path (buf) and name (s); any length - the temporary folder may be
    // longer than MAX_PATH bytes (a user name in Cyrillic or Chinese letters)
    CSalHeapString bufStr;
    char* s = strrchr(name, '\\');
    if (s == NULL || !bufStr.Copy(name)) // the cache's names are full paths, so only low memory
    {
        TRACE_E(LOW_MEMORY);
        DiskCache.ReleaseName(dcFileName, FALSE);
        SalMessageBox(HWindow, LoadStrU8(IDS_PACKERR_NOMEM), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    char* buf = bufStr.Get();
    buf[s - name] = 0;
    s++;

    char dosName[SAL_FIND_DOSNAME_U8];
    dosName[0] = 0;
    WIN32_FIND_DATAW data;
    if (!exists) // we must unpack it
    {

        BeginStopRefresh(); // the snooper can take a break
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
        HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
        // feature 525: a plug-in takes a target folder of less than MAX_PATH bytes (its interface, as in
        // UnpackZIPArchive) - a longer temporary folder is refused for it, an external archiver takes it
        BOOL folderOK = strlen(buf) < MAX_PATH || PackUnpackerTakesLongTarget(GetZIPArchive());
        // feature 146: not from an archive whose name leads elsewhere now (a re-pointed letter): the
        // edited copy would be another archive's member, packed back here once the letter returned
        if (folderOK && !RefuseOperationIfArchiveMoved(HWindow, GetZIPArchive()) &&
            PackUnpackOneFile(this, GetZIPArchive(), PluginData.GetInterface(),
                              nameInArchive, f, buf,
                              NULL, NULL))
        {
            SetCursor(oldCur);
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);

            HANDLE find = SalFindFirstFile(name, &data);
            if (find != INVALID_HANDLE_VALUE)
            {
                HANDLES(FindClose(find));
                fileSize = CQuadWord(data.nFileSizeLow, data.nFileSizeHigh);
                lastWrite = data.ftLastWriteTime;
                attr = data.dwFileAttributes;
                SalConvertFindDataW(&data, NULL, NULL, 0, dosName, sizeof(dosName));
            }

            DiskCache.NamePrepared(dcFileName, fileSize);
            EndStopRefresh(); // the snooper resumes now
        }
        else
        {
            SetCursor(oldCur);
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
            DiskCache.ReleaseName(dcFileName, FALSE); // not unpacked, nothing to cache
            EndStopRefresh();                         // the snooperresumes now
            if (!folderOK)
            {
                SalMessageBox(HWindow, LoadStrU8(IDS_UNPACKTOOLONGNAME),
                              LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            }
            return;
        }
    }



    // feature 112: the copy's stamp is taken and the copy is tracked and locked BEFORE the editor or
    // the association is launched. The stamp of a copy that already existed (F3 first, or the other
    // panel's copy) was read after the launch - an editor that wrote before that read (a script, a
    // quick tool) made its edit part of the stamp, and the edit was dropped as "unchanged" at the
    // update. And AddFile's FALSE meant both "already tracked" and "low memory": on low memory the
    // copy the editor had just opened was released, i.e. deleted. Now a copy that cannot be tracked is
    // not edited at all, and a tracked copy holds the panel's EDIT lock while the launch runs (a flush
    // of the other panel meanwhile can no longer mark it out of date - see salcacheedit.h). No panel
    // refreshes until the launch is done (a refresh of this panel would pack and release the copy the
    // editor is about to open - the request of GetName() used to keep it on disk until the launch)
    BeginStopRefresh(); // the snooper takes a break
    if (fileSize == CQuadWord(-1, -1))
    {
        HANDLE find = SalFindFirstFile(name, &data);
        if (find != INVALID_HANDLE_VALUE)
        {
            HANDLES(FindClose(find));
            fileSize = CQuadWord(data.nFileSizeLow, data.nFileSizeHigh);
            lastWrite = data.ftLastWriteTime;
            attr = data.dwFileAttributes;
            SalConvertFindDataW(&data, NULL, NULL, 0, dosName, sizeof(dosName));
        }
    }

    // the launch below works on a copy of the name: 'name' (and 's') point into the disk-cache record,
    // which only the lock keeps alive - a release re-entered during the launch (Ctrl+R ends
    // StopRefresh by force, CM_ACTIVEREFRESH in mainwnd3.cpp) would leave them dangling
    CSalHeapString launchName;
    if (!launchName.Copy(name))
    {
        TRACE_E(LOW_MEMORY);
        DiskCache.ReleaseName(dcFileName, FALSE);
        EndStopRefresh();
        SalMessageBox(HWindow, LoadStrU8(IDS_PACKERR_NOMEM), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    char* launchS = s != NULL ? launchName.Get() + (s - name) : NULL;

    CFileTimeStampsAddResult tracked = UnpackedAssocFiles.AddFile(GetZIPArchive(), zipPath, buf, s, dosName,
                                                                  lastWrite, fileSize, attr, &arcStamp);
    if (tracked == ftsarAdded) // this file doesn't have the disk-cache 'lock' object ExecuteAssocEvent yet
    {
        // arcCacheCacheCopies has no effect – caching is done until the archive is closed, we won't unpack
        // earlier; feature 112: an EDIT lock - a flush never marks the copy out of date while it is held
        if (!DiskCache.AssignName(dcFileName, ExecuteAssocEvent, FALSE, crtCacheEdit))
        {
            // low memory: the request of GetName() is gone with the failed call; the copy is not
            // tracked and not edited - without another user the flush deletes it
            TRACE_E("CFilesWindow::ExecuteFromArchive(): unable to lock the copy for editing.");
            UnpackedAssocFiles.RemoveLastAdded();
            DiskCache.FlushOneFile(dcFileName);
            EndStopRefresh();
            SalMessageBox(HWindow, LoadStrU8(IDS_PACKERR_NOMEM), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
    }
    else
    {
        // ftsarAlreadyTracked: it is unnecessary to add the same 'lock' object to a tmp file (it holds
        // the panel's edit lock, so releasing the request does not delete it); ftsarFailed: low memory -
        // the copy is released and not edited (feature 112: it used to be released AFTER the editor had
        // opened it - deleted under the editor, the edit never offered). ftsarFailed also covers a list
        // that belongs to another archive (CFileTimeStamps::AddFile's "unexpected situation" - the list
        // is emptied whenever the panel leaves its archive, so it cannot happen); the message is the
        // low-memory one, the only reachable cause
        DiskCache.ReleaseName(dcFileName, FALSE);
        if (tracked == ftsarFailed)
        {
            EndStopRefresh();
            SalMessageBox(HWindow, LoadStrU8(IDS_PACKERR_NOMEM), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
    }
    AssocUsed = TRUE;

    // launching the default item from the context menu (association)
    if (edit)
    {
        if (editWithMenuParent != NULL && editWithMenuPoint != NULL)
        {
            EditFileWith(launchName.Get(), editWithMenuParent, editWithMenuPoint);
        }
        else
            EditFile(launchName.Get());
    }
    else
    {
        if (launchS != NULL)
        {
            HCURSOR oldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
            MainWindow->SetDefaultDirectories();
            ExecuteAssociation(GetListBoxHWND(), buf, launchS);
            SetCursor(oldCur);
        }
    }
    EndStopRefresh(); // the snooper resumes now
}

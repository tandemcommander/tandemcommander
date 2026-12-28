// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "cfgdlg.h"
#include "dialogs.h"
#include "mainwnd.h"
#include "usermenu.h"
#include "plugins.h"
#include "fileswnd.h"
#include "saltreeview.h" // feature 454
#include "stswnd.h"
#include "snooper.h"
#include "zip.h"
#include "shellib.h"
#include "pack.h"
#include "thumbnl.h"
#include "geticon.h"
#include "shiconov.h"
#include "saluncserver.h" // feature 284
#include "saldirlinefilter.h" // feature 498
#include "salpathfits.h"      // feature 525

//
// ****************************************************************************
// CFilesWindowAncestor
//

CFilesWindowAncestor::CFilesWindowAncestor()
{
    CALL_STACK_MESSAGE_NONE
    Files = new CFilesArray;
    Dirs = new CFilesArray;
    SelectedCount = 0;

    Path[0] = 0;
    SuppressAutoRefresh = FALSE;
    EquivalentPairNoticeShown = FALSE;
    EquivalentPairNoticeName[0] = 0;
    PanelType = ptDisk;
    MonitorChanges = TRUE;
    DriveType = DRIVE_UNKNOWN;

    ArchiveDir = NULL;
    ZIPArchive[0] = 0;
    ZIPPath[0] = 0;
    SalFileIdentityClear(&ZIPArchiveIdentity); // feature 144
    ZIPArchiveCacheKeyFailed = FALSE;

    PluginFS.Init(NULL, NULL, NULL, NULL, NULL, NULL, -1, 0, 0, 0);
    PluginFSDir = NULL;
    PluginIconsType = pitSimple;
    SimplePluginIcons = NULL;

    char buf[MAX_PATH];
    SalGetSystemDirectoryU8(buf, MAX_PATH);
    GetRootPath(Path, buf);

    OnlyDetachFSListing = FALSE;
    NewFSFiles = NULL;
    NewFSDirs = NULL;
    NewFSPluginFSDir = NULL;
    NewFSIconCache = NULL;

    PluginIface = NULL;
    PluginIfaceLastIndex = -1;
}

CFilesWindowAncestor::~CFilesWindowAncestor()
{
    CALL_STACK_MESSAGE1("CFilesWindowAncestor::~CFilesWindowAncestor()");
    if (Files != NULL)
        delete Files;
    if (Dirs != NULL)
        delete Dirs;
    if (PluginFS.NotEmpty() || PluginData.NotEmpty() ||
        ArchiveDir != NULL || PluginFSDir != NULL)
    {
        TRACE_E("Unexpected situation in CFilesWindowAncestor::~CFilesWindowAncestor()");
    }
}

DWORD
CFilesWindowAncestor::CheckPath(BOOL echo, const char* path, DWORD err, BOOL postRefresh, HWND parent)
{
    CALL_STACK_MESSAGE5("CFilesWindowAncestor::CheckPath(%d, %s, 0x%X, %d, )", echo, path, err, postRefresh);

    parent = (parent == NULL) ? HWindow : parent;
    if (path == NULL)
        path = GetPath();

    return SalCheckPath(echo, path, err, postRefresh, parent);
}

void CFilesWindowAncestor::ReleaseListing()
{
    CALL_STACK_MESSAGE_NONE

        ((CFilesWindow*)this)
            ->VisibleItemsArray.InvalidateArr();
    ((CFilesWindow*)this)->VisibleItemsArraySurround.InvalidateArr();
    // feature 244: the listing released is the full one (a search in the new mode ends at every
    // path change before this; this is the safety net)
    if (((CFilesWindow*)this)->QFActive)
    {
        TRACE_E("CFilesWindowAncestor::ReleaseListing(): unexpected filtered view, the quick search ends");
        ((CFilesWindow*)this)->QFMode = TRUE; // EndQuickSearch puts the full listing back only in the new mode
        ((CFilesWindow*)this)->EndQuickSearch();
    }
    if (OnlyDetachFSListing)
    {
        // disconnect the listing from the panel including icons
        Files = NewFSFiles;
        Dirs = NewFSDirs;
        SetPluginFSDir(NewFSPluginFSDir);
        PluginData.Init(NULL, NULL, NULL, NULL, 0);
        if (NewFSIconCache != NULL)
            ((CFilesWindow*)this)->IconCache = NewFSIconCache;
        ((CFilesWindow*)this)->SetValidFileData(GetPluginFSDir()->GetValidData());

        OnlyDetachFSListing = FALSE;
        NewFSFiles = NULL;
        NewFSDirs = NULL;
        NewFSPluginFSDir = NULL;
        NewFSIconCache = NULL;
    }
    else
    {
        ReleaseListingBody(PanelType, ArchiveDir, PluginFSDir, PluginData, Files, Dirs, FALSE);
    }
    SelectedCount = 0;
}

BOOL CFilesWindowAncestor::IsPathFromActiveFS(const char* fsName, char* fsUserPart, int fsUserPartSize, int& fsNameIndex,
                                              BOOL& convertPathToInternal, BOOL* tooLong)
{
    CALL_STACK_MESSAGE_NONE
    if (tooLong != NULL)
        *tooLong = FALSE;
    fsNameIndex = -1;
    if (Is(ptPluginFS) && PluginFS.NotEmpty())
    {
        if (Plugins.AreFSNamesFromSamePlugin(PluginFS.GetPluginFSName(), fsName, fsNameIndex)) // we compare whether the file systems are from the same plug-in
        {
            if (convertPathToInternal)
            {
                if (!PluginFS.GetPluginInterfaceForFS()->ConvertPathToInternal(fsName, fsNameIndex, fsUserPart, fsUserPartSize))
                { // feature 528
                    if (tooLong != NULL)
                        *tooLong = TRUE;
                    return FALSE;
                }
                convertPathToInternal = FALSE;
            }
            return PluginFS.IsOurPath(PluginFS.GetPluginFSNameIndex(), fsNameIndex, fsUserPart);
        }
    }
    return FALSE;
}

BOOL CFilesWindowAncestor::GetGeneralPath(char* buf, int bufSize, BOOL convertFSPathToExternal)
{
    CALL_STACK_MESSAGE_NONE
    if (bufSize == 0)
        return FALSE;
    BOOL ret = TRUE;
    if (Is(ptDisk))
    {
        int l = (int)strlen(GetPath());
        if (l >= bufSize)
        {
            l = bufSize - 1;
            ret = FALSE;
        }
        memcpy(buf, GetPath(), l);
        buf[l] = 0;
    }
    else
    {
        if (Is(ptZIPArchive))
        {
            CSalPathBuf tmp; // archive + in-archive path may both be long (feature 004)
            BOOL ok = tmp.Set(GetZIPArchive());
            if (ok && GetZIPPath()[0] != 0)
            {
                if (GetZIPPath()[0] != '\\')
                    ok = tmp.Append("\\");
                if (ok)
                    ok = tmp.Append(GetZIPPath());
            }
            int l = ok ? tmp.Length() : 0;
            if (l >= bufSize)
            {
                l = bufSize - 1;
                ret = FALSE;
            }
            memcpy(buf, tmp.Get(), l);
            buf[l] = 0;
        }
        else
        {
            if (Is(ptPluginFS))
            {
                CSalMaxPathBuffer buf2; // feature 528: any length the file system has
                if (buf2.Get() == NULL)
                    TRACE_E(LOW_MEMORY);
                int prefix = (int)strlen(PluginFS.GetPluginFSName()) + 1;
                if (buf2.Get() != NULL && PluginFS.NotEmpty() && PluginFS.GetCurrentFullPath(buf2, buf2.Size()) &&
                    (!convertFSPathToExternal ||
                     PluginFS.GetPluginInterfaceForFS()->ConvertPathToExternal(PluginFS.GetPluginFSName(),
                                                                               PluginFS.GetPluginFSNameIndex(),
                                                                               buf2.Get() + prefix, buf2.Size() - prefix)))
                {
                    int l = (int)strlen(buf2);
                    if (l >= bufSize)
                    {
                        l = bufSize - 1;
                        ret = FALSE;
                    }
                    memcpy(buf, buf2, l);
                    buf[l] = 0;
                }
                else
                {
                    buf[0] = 0;
                    ret = FALSE;
                }
            }
            else
            {
                buf[0] = 0;
                ret = FALSE;
            }
        }
    }
    return ret;
}

void CFilesWindowAncestor::SetPath(const char* path)
{
    CALL_STACK_MESSAGE2("CFilesWindowAncestor::SetPath(%s)", path);
    // feature 092: "the path changed" by the file system's rule
    if (SuppressAutoRefresh && (!Is(ptDisk) || !SalPathEqualOrdinalCI(path, Path)))
        SuppressAutoRefresh = FALSE;
    if (!SalPathEqualOrdinalCI(path, Path))
        EquivalentPairNoticeShown = FALSE; // new path - the FR-007 notice may be shown again
    DetachDirectory((CFilesWindow*)this);
    strcpy(Path, path);

    CReadingServer asking(Path); // feature 559

    //--- detection of file-based compression/encryption and FAT32
    DWORD dummy1, flags;
    if ((Is(ptDisk) || Is(ptZIPArchive)) &&
        MyGetVolumeInformation(path, NULL, NULL, NULL, NULL, 0, NULL, &dummy1, &flags, NULL, 0))
    {
        ((CFilesWindow*)this)->FileBasedCompression = (flags & FS_FILE_COMPRESSION) != 0 && Is(ptDisk);
        ((CFilesWindow*)this)->FileBasedEncryption = (flags & FILE_SUPPORTS_ENCRYPTION) != 0 && Is(ptDisk);
        ((CFilesWindow*)this)->SupportACLS = (flags & FS_PERSISTENT_ACLS) != 0 && Is(ptDisk);
    }
    else
    {
        ((CFilesWindow*)this)->FileBasedCompression = FALSE;
        ((CFilesWindow*)this)->FileBasedEncryption = FALSE;
        ((CFilesWindow*)this)->SupportACLS = FALSE;
    }

    MonitorChanges = FALSE;
    DriveType = DRIVE_UNKNOWN;
    if (!Is(ptPluginFS)) // pluginFS handles changes differently...
    {
        DriveType = MyGetDriveType(Path);
        const BOOL givenUp = CSalAnswering::IsGivenUp(); // feature 559: a server that does not answer is not asked again
        if (givenUp)
            DriveType = DRIVE_REMOTE;
        switch (DriveType)
        {
        case DRIVE_REMOVABLE:
        {
            BOOL isDriveFloppy = FALSE; // floppies have their own configuration beside other removable drives
            int drv = UpperCase[Path[0]] - 'A' + 1;
            if (drv >= 1 && drv <= 26) // we perform a range check just to be sure
            {
                DWORD medium = GetDriveFormFactor(drv);
                if (medium == 350 || medium == 525 || medium == 800 || medium == 1)
                    isDriveFloppy = TRUE;
            }
            MonitorChanges = isDriveFloppy ? Configuration.DrvSpecFloppyMon : Configuration.DrvSpecRemovableMon;
            break;
        }

        case DRIVE_REMOTE:
        {
            MonitorChanges = Configuration.DrvSpecRemoteMon;
            break;
        }

        case DRIVE_CDROM:
        {
            MonitorChanges = Configuration.DrvSpecCDROMMon;
            break;
        }

        default: // case DRIVE_FIXED:   // not only fixed drives but also the others (RAM DISK, etc.)
        {
            MonitorChanges = Configuration.DrvSpecFixedMon;
            break;
        }
        }

        // we handle suppression of auto refresh
        if (SuppressAutoRefresh || givenUp)
            MonitorChanges = FALSE;

        if (MonitorChanges)
            AddDirectory((CFilesWindow*)this, Path, DriveType == DRIVE_REMOVABLE || DriveType == DRIVE_FIXED);
        else // if changes are not monitored, Snooper does not call SetAutomaticRefresh -> we do it here
        {
            ((CFilesWindow*)this)->SetAutomaticRefresh(FALSE, TRUE);
        }
    }
    else // ptPluginFS - do not perform any refreshes; the plug-in manages them itself
    {
        ((CFilesWindow*)this)->SetAutomaticRefresh(TRUE, TRUE);
    }
}

CFilesArray*
CFilesWindowAncestor::GetArchiveDirFiles(const char* zipPath)
{
    CALL_STACK_MESSAGE_NONE
    if (zipPath == NULL)
        zipPath = ZIPPath;
    return ArchiveDir->GetFiles(zipPath);
}

CFilesArray*
CFilesWindowAncestor::GetArchiveDirDirs(const char* zipPath)
{
    CALL_STACK_MESSAGE_NONE
    if (zipPath == NULL)
        zipPath = ZIPPath;
    return ArchiveDir->GetDirs(zipPath);
}

CFilesArray*
CFilesWindowAncestor::GetFSFiles()
{
    CALL_STACK_MESSAGE_NONE
    return PluginFSDir->GetFiles("");
}

CFilesArray*
CFilesWindowAncestor::GetFSDirs()
{
    CALL_STACK_MESSAGE_NONE
    return PluginFSDir->GetDirs("");
}

CPluginData*
CFilesWindowAncestor::GetPluginDataForPluginIface()
{
    return Plugins.GetPluginData(PluginIface, &PluginIfaceLastIndex);
}

void CFilesWindowAncestor::SetZIPPath(const char* path)
{
    CALL_STACK_MESSAGE_NONE
    if (*path == '\\')
        path++; // ZIPPath will not start with '\\'
    int l = (int)strlen(path);
    if (l > 0 && path[l - 1] == '\\')
        l--; // ZIPPath will not end with '\\'
    memcpy(ZIPPath, path, l);
    ZIPPath[l] = 0;
}

void CFilesWindowAncestor::SetZIPArchive(const char* archive)
{
    CALL_STACK_MESSAGE_NONE
    strcpy(ZIPArchive, archive);
    ZIPArchiveCacheKey.Free();                 // feature 109: the key belongs to the previous archive
    SalFileIdentityClear(&ZIPArchiveIdentity); // feature 144: so does the identity
    ZIPArchiveFinalPath.Free();                // feature 145: and where the name led
    ZIPArchiveCacheKeyFailed = FALSE;
}

BOOL CFilesWindowAncestor::GetArchiveCacheKey(CSalHeapString& key, size_t reserve)
{
    CALL_STACK_MESSAGE_NONE
    if (ZIPArchiveCacheKey.Get() != NULL)
        return key.Copy(ZIPArchiveCacheKey.Get(), reserve);
    if (ZIPArchiveCacheKeyFailed)
    {
        // feature 144: the key could not be built when the archive was opened - the one built from
        // the name might be the other panel's, which the choice ruled out (its copies would be shared)
        key.Free();
        return FALSE;
    }
    // not set and no failure recorded (SetArchiveCacheKey109 has not run for this name): the key built
    // from the name, as every user of the key gets it the same way while the archive is open
    char* k = SalNameIdentityKeyAlloc(ZIPArchive, -1, reserve);
    if (k == NULL)
    {
        key.Free();
        return FALSE;
    }
    key.Adopt(k, strlen(k) + 1 + reserve);
    return TRUE;
}

BOOL CFilesWindowAncestor::ArchiveNameLeadsElsewhere(const char* name, HANDLE h)
{
    CALL_STACK_MESSAGE_NONE
    if (name == NULL || !SalPathEqualOrdinalCI(name, ZIPArchive))
        return FALSE; // another name: no decision, as before
    if (h == INVALID_HANDLE_VALUE)
        h = NULL;
    BOOL elsewhere = FALSE;
    if (ZIPArchiveFinalPath.Get() != NULL)
    {
        char* now = h != NULL ? SalGetFinalPathOfHandleU8Alloc(h) : SalGetFinalPathU8Alloc(name);
        if (now != NULL)
        {
            elsewhere = !SalPathEqualOrdinalCI(now, ZIPArchiveFinalPath.Get());
            if (elsewhere)
                TRACE_I("ArchiveNameLeadsElsewhere: " << name << " led to " << ZIPArchiveFinalPath.Get() << ", now to " << now);
            free(now);
        }
    }
    // review of 145: another volume mounted at the same letter (a container, a re-mapped drive to
    // a share of another volume) keeps the DOS path - the volume serial of 144's identity tells it;
    // an archiver replacing the file in place keeps the serial
    if (!elsewhere && ZIPArchiveIdentity.Valid && ZIPArchiveIdentity.Has64)
    {
        CSalFileIdentity now;
        BOOL read = h != NULL ? SalFileIdentityFromHandle(h, &now) : SalGetFileIdentity(name, FALSE, &now, FALSE);
        if (read && now.Has64 && now.Vsn32 != ZIPArchiveIdentity.Vsn32)
        {
            TRACE_I("ArchiveNameLeadsElsewhere: " << name << " is on another volume now");
            elsewhere = TRUE;
        }
    }
    return elsewhere;
}

BOOL CFilesWindowAncestor::ShowsArchiveThatMoved(const char* archiveName)
{
    CALL_STACK_MESSAGE_NONE
    return PanelType == ptZIPArchive && archiveName != NULL && SalPathEqualOrdinalCI(archiveName, ZIPArchive) &&
           ArchiveNameLeadsElsewhere(archiveName, NULL);
}

BOOL CFilesWindow::RefuseOperationIfArchiveMoved(HWND parent, const char* archiveName)
{
    CALL_STACK_MESSAGE2("CFilesWindow::RefuseOperationIfArchiveMoved(, %s)", archiveName);
    if (!ShowsArchiveThatMoved(archiveName))
        return FALSE;
    TRACE_I("RefuseOperationIfArchiveMoved: " << archiveName << " leads elsewhere than when it was listed - refused, refreshing");
    if (!AssocUsed) // with edits pending the refresh shows the same note itself (ChangePathToArchive)
    {
        CSalHeapString buf;
        if (buf.Printf(LoadStrU8(IDS_ARCHIVEREFRESHEDIT), archiveName))
            SalMessageBox(parent, buf.Text(), LoadStrU8(IDS_INFOTITLE), MB_OK | MB_ICONINFORMATION);
    }
    // the refresh idiom of OfferArchiveUpdateIfNeeded (deferred while refreshes are stopped)
    HANDLES(EnterCriticalSection(&TimeCounterSection));
    int t = MyTimeCounter++;
    HANDLES(LeaveCriticalSection(&TimeCounterSection));
    PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t);
    return TRUE;
}

void CFilesWindowAncestor::RereadZIPArchiveFinalPath()
{
    CALL_STACK_MESSAGE_NONE
    char* now = SalGetFinalPathU8Alloc(ZIPArchive);
    ZIPArchiveFinalPath.Free();
    if (now != NULL)
        ZIPArchiveFinalPath.Adopt(now, strlen(now) + 1);
}

BOOL CFilesWindowAncestor::SamePath(CFilesWindowAncestor* other)
{
    CALL_STACK_MESSAGE_NONE
    int l1 = (int)strlen(Path);
    if (l1 > 0 && Path[l1 - 1] == '\\')
        l1--;
    int l2 = (int)strlen(other->Path);
    if (l2 > 0 && other->Path[l2 - 1] == '\\')
        l2--;
    return (PanelType == ptDisk || PanelType == ptZIPArchive) &&
           (other->PanelType == ptDisk || other->PanelType == ptZIPArchive) &&
           SalNameEqualOrdinalCI(Path, l1, other->Path, l2); // feature 092: no byte-length test, equal names may differ in UTF-8 length
}

//
// ****************************************************************************
// CFilesWindow
//

// 'ext' in lower case is 'lowerExt' (the way the panel forms the keys of the associations)
static BOOL HasLowerCaseExt(const char* ext, const char* lowerExt)
{
    while (*ext != 0 && (char)LowerCase[(unsigned char)*ext] == *lowerExt)
    {
        ext++;
        lowerExt++;
    }
    return *ext == 0 && *lowerExt == 0;
}

void IconThreadThreadFBodyAux(const char* path, SHFILEINFO& shi, CIconSizeEnum iconSize)
{
    CALL_STACK_MESSAGE_NONE
    __try
    {
        // do not let a default icon be returned; if it fails, simple icons are used
        if (!GetFileIcon(path, FALSE, &shi.hIcon, iconSize, FALSE, FALSE))
            shi.hIcon = NULL;

        // We switched to our own implementation (lower memory usage, working XOR icons)
        // Additionally it does not support obtaining EXTRALARGE and JUMBO icons; accessing the system image list is required
        //SHGetFileInfo(path, 0, &shi, sizeof(shi),
        //              SHGFI_ICON | SHGFI_SMALLICON | SHGFI_SHELLICONSIZE);
    }
    __except (CCallStack::HandleException(GetExceptionInformation(), 4))
    {
        FGIExceptionHasOccured++;
        shi.hIcon = NULL;
    }
}

unsigned IconThreadThreadFBody(void* parameter)
{
    CALL_STACK_MESSAGE1("IconThreadThreadFBody()");

    SetThreadNameInVCAndTrace("IconsReader");
    TRACE_I("Begin");
    CFilesWindow* window = (CFilesWindow*)parameter;

    // let shell extensions that retrieve icons via IconHandler and other COM/OLE stuff work correctly
    if (OleInitialize(NULL) != S_OK)
        TRACE_E("Error in OleInitialize.");

    IShellIconOverlayIdentifier** iconReadersIconOverlayIds = ShellIconOverlays.CreateIconReadersIconOverlayIds();

    HANDLE handles[2];
    handles[0] = window->ICEventTerminate;
    handles[1] = window->ICEventWork;
    DWORD wait = WAIT_TIMEOUT;
    BOOL run = TRUE;
    BOOL firstRound = TRUE; // on error a REFRESH is sent, but only the first time

    CSalamanderThumbnailMaker thumbMaker(window);

    while (run)
    {
        if (wait == WAIT_TIMEOUT) // otherwise wait is already set from work mode
            wait = WaitForMultipleObjects(2, handles, FALSE, INFINITE);

        switch (wait)
        {
        case WAIT_OBJECT_0 + 1: // work
        {
            CALL_STACK_MESSAGE1("IconThreadThreadFBody::work");
            window->IconCacheValid = FALSE; // required for refreshes when the icon reader sleeps or wakes up; otherwise the main thread sets it

            // j.r. the original 200 ms delay was probably too long, reduced to 20 ms
            // j.r. 20 ms was still short; the thread could start when Enter was held
            // Petr: the main thread repaints with higher priority; with this sleep here
            //       icon overlays (e.g., Tortoise SVN) flickered even more than they do now
            // give the main thread some time to draw and to quickly interrupt when changing directories
            // (now used only as a "pause" during which RefreshDirectory() can push new icons into the cache, see 'WaitBeforeReadingIcons')
            if (window->WaitBeforeReadingIcons > 0)
                Sleep(window->WaitBeforeReadingIcons);
            if (window->WaitOneTimeBeforeReadingIcons > 0)
            {
                DWORD time = window->WaitOneTimeBeforeReadingIcons;
                window->WaitOneTimeBeforeReadingIcons = 0;
                Sleep(time); // wait before starting to read icon overlays; during this wait all notifications about changes from Tortoise SVN should arrive (see IconOverlaysChangedOnPath())
            }

            // feature 525: the item's path and its wide copy, any length Windows opens; low memory = no
            // icon is read in this round (the simple icons stay, as for icons that cannot be read)
            CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 10> path;
            CSalHeapArray<WCHAR, SAL_MAX_PATH_W + 10> wPath;
            BOOL pathsAllocated = path.Get() != NULL && wPath.Get() != NULL;
            if (!pathsAllocated)
                TRACE_E(LOW_MEMORY);

            HANDLES(EnterCriticalSection(&window->ICSleepSection));

            // should we start new work (wake-up -> sleep -> wake-up) or terminate?
            wait = WaitForMultipleObjects(2, handles, FALSE, 0);

            //        BOOL postRefresh = FALSE;
            if (wait == WAIT_TIMEOUT && !window->ICStopWork && pathsAllocated)
            {
                //          TRACE_I("Start reading.");
                window->ICWorking = TRUE;

                CIconSizeEnum iconSize = window->GetIconSizeForCurrentViewMode();

                CIconList* iconList;
                int iconListIndex;
                SHFILEINFO shi; // for historical reasons (SHGetFileInfo) shi.hIcon is used for all icon types

                // prepare the full path for files/directories being loaded (only when window->Is(ptDisk))
                path[0] = 0;
                wPath[0] = 0;
                char* name = path;
                WCHAR* wName = wPath;
                BOOL pathIsInvalid = FALSE;
                BOOL isGoogleDrivePath = FALSE;
                BOOL isCloudSyncRootPath = FALSE;
                if (window->Is(ptDisk))
                {
                    int l = (int)strlen(window->GetPath());
                    // feature 525: the shell gives icons of items in a folder of any length (measured with
                    // 287 and 1,263 units; it was 259 bytes: no icons in a folder of 87 CJK letters)
                    if (l == 0 || l >= SAL_MAX_PATH_UTF8)
                    {
                        pathIsInvalid = TRUE;
                        l = 0;
                    }
                    else
                    {
                        memmove(path, window->GetPath(), l);
                        if (path[l - 1] != '\\')
                            path[l++] = '\\';
                        name = path + l; // pointer to the location of the name in the full path
                        *name = 0;
                        // the panel path is UTF-8 (feature 004); the wide prefix may be
                        // shorter than 'l' bytes, so 'wName' must point past the converted
                        // prefix, not at wPath + l (feature 526: SalLegacyToW)
                        int wl = SalLegacyToW(path, l, wPath, wPath.Size()); // includes the null terminator
                        if (wl == 0) // does not fit (no such path) or low memory: no icons, never another folder's
                        {
                            wPath[0] = 0;
                            wl = 1;
                        }
                        wName = wPath + (wl - 1);
                        *wName = 0;
                        pathIsInvalid = wPath[0] == 0 || !PathContainsValidComponents(path, FALSE);
                        if (pathIsInvalid)
                            TRACE_I("Path contains invalid components, shell cannot read icons from such paths! Path: " << path.Get());
                        isGoogleDrivePath = ShellIconOverlays.IsGoogleDrivePath(path);
                        // feature 059: cloud-files sync roots get the "sync pending"
                        // badge fallback (PKEY_StorageProviderState), checked once per cycle.
                        // CfGetSyncRootInfoByPath can block (e.g. an unresponsive network
                        // share), and unlike everything else in this setup block it is real
                        // I/O - the first such call ever placed while ICSleepSection is held.
                        // Leave the section for it (same pattern the item loop already uses
                        // around GetIconOverlayIndex below) so SleepIconCacheThread() on the
                        // main thread - called from many common panel operations - cannot
                        // block on this main-thread-blocking wait for the call's duration.
                        // (a goto-to-GO_SLEEP_MODE style early-out is not usable this early:
                        // it would skip the initialization of several variables declared
                        // below in this same block, which C++ forbids)
                        HANDLES(LeaveCriticalSection(&window->ICSleepSection));
                        isCloudSyncRootPath = CShellIconOverlays::IsCloudSyncRootPath(wPath);
#ifdef _DEBUG
                        // test seam (feature 454 test phase): a slow sync-root query, as on a share
                        // that answers late - widens the window in which the panel may ask the
                        // reader to sleep while it is outside ICSleepSection
                        if (GetEnvironmentVariableW(L"TC_PROBE_SLOW_SYNCROOT_QUERY", NULL, 0) > 0)
                            Sleep(250);
#endif // _DEBUG
                        HANDLES(EnterCriticalSection(&window->ICSleepSection));
                    }
                }

                BOOL readOnlyVisibleItems = window->InactWinOptimizedReading; // refreshes from the snooper in an inactive window: read only visible icons/thumbnails/overlays to save CPU time (we are in the background)
                                                                              //          if (readOnlyVisibleItems) TRACE_I("Refresh in inactive window, reading only visible icons...");
                BOOL readOnlyVisibleItemsDueToUMI = FALSE;                    // description below
                if (!readOnlyVisibleItems && UserMenuIconBkgndReader.IsReadingIcons())
                {
                    //            TRACE_I("Reading of usermenu icons is in progress, reading only visible icons...");
                    readOnlyVisibleItems = TRUE;
                    readOnlyVisibleItemsDueToUMI = TRUE;
                }

                BOOL readThumbnails = window->UseThumbnails; // should we try to load thumbnails?

                if (window->StopThumbnailLoading)
                    readThumbnails = FALSE; // unwanted wake-up - at least suppress thumbnail loading

                BOOL pluginFSIconsFromPlugin = window->Is(ptPluginFS) &&
                                               window->GetPluginIconsType() == pitFromPlugin;
                BOOL pluginFSIconsFromRegistry = window->Is(ptPluginFS) &&
                                                 window->GetPluginIconsType() == pitFromRegistry;

                BOOL waitBeforeFirstReadIcon = FALSE; // TRUE only when jumping to SECOND_ROUND:
                BOOL repeatedRound = FALSE;           // TRUE when icons/thumbnails are reloaded because user-menu icon reading is still in progress

            SECOND_ROUND: // if some icon cannot be read from disk, a second attempt is made at the end

                DWORD wanted = -1;                                 // invalid -> does nothing and then sleeps
                if (window->Is(ptDisk) || pluginFSIconsFromPlugin) // disk + FS/icons-from-plugin
                {
                    wanted = 0; // first load new icons and only then the old ones
                }
                else
                {
                    if (window->Is(ptZIPArchive) || pluginFSIconsFromRegistry) // archive + FS/icons-from-registry
                    {
                        wanted = 3; // our icons are determined by their icon location
                    }
                    else
                        TRACE_E("Unexpected situation.");
                }
                // feature 454 test phase (G1 D1): the panel may have asked for sleep while the reader was
                // outside ICSleepSection (the sync-root query above): SleepIconCacheThread() then went
                // through at once and the panel may be replacing Files/Dirs right now - touch none of
                // them and go to sleep (the crash "Index is out of range" in the overlay loop below)
                BOOL sleepRequested = window->ICSleep;
                // before starting set "ReadingDone" of all icon-cache items and "IconOverlayDone" of all panel items to FALSE
                int x;
                if (!repeatedRound && !sleepRequested)
                    for (x = 0; x < window->IconCache->Count; x++)
                        window->IconCache->At(x).SetReadingDone(0);
                if (firstRound && !repeatedRound && !sleepRequested)
                {
                    for (x = 0; x < window->Files->Count; x++)
                        window->Files->At(x).IconOverlayDone = 0;
                    for (x = 0; x < window->Dirs->Count; x++)
                        window->Dirs->At(x).IconOverlayDone = 0;
                }

                BOOL failed = FALSE;
                BOOL destroyPluginIcon = TRUE;

                int selectMode = 1;
                // 1 = sequential traversal (VisibleItemsArray.IsArrValid() == FALSE),
                // 2 = traversal according to VisibleItemsArray,
                // 3 = traversal according to VisibleItemsArraySurround,
                // 4 = sequential traversal (VisibleItemsArray.IsArrValid() == TRUE)

                BOOL canReadIconOverlays = firstRound && window->Is(ptDisk) && iconReadersIconOverlayIds != NULL;
                BOOL readIconOverlaysNow = FALSE; // TRUE = reading overlays now, FALSE = reading icons + thumbnails

                //          TRACE_I("wanted=" << wanted << ", selectMode=" << selectMode);

                int lastVisArrVersion = -1;
                BOOL someNameSkipped = FALSE;
                int thumbnailFlag = 0;
                int i = 0;
                if (sleepRequested)
                    goto GO_SLEEP_MODE;
                while (1)
                {
                    BOOL callWaitForObjects = TRUE;                                                                        // optimization only - while searching for an item (takes almost no time) WaitForMultipleObjects is not called
                    if (i < (readIconOverlaysNow ? window->Files->Count + window->Dirs->Count : window->IconCache->Count)) // loading an icon from a file/directory or retrieving icon overlay for a file/directory
                    {
                        CIconData* iconData = readIconOverlaysNow ? NULL : &window->IconCache->At(i);

                        BOOL skipName = FALSE;
                        if (selectMode == 1)
                        {
                            int visArrVer;
                            if (window->VisibleItemsArray.IsArrValid(&visArrVer))
                            {
                                i = 0;
                                lastVisArrVersion = visArrVer;
                                selectMode = 2;
                                //                  TRACE_I("selectMode=" << selectMode);
                                readIconOverlaysNow = FALSE;
                                //                  TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                                continue;
                            }
                        }
                        else
                        {
                            if (selectMode == 2 || selectMode == 3)
                            {
                                int visArrVer;
                                BOOL visArrValid;
                                BOOL cont;
                                if (selectMode == 2)
                                {
                                    if (readIconOverlaysNow)
                                        cont = window->VisibleItemsArray.ArrContainsIndex(i, &visArrValid, &visArrVer);
                                    else
                                        cont = window->VisibleItemsArray.ArrContains(iconData->NameAndData,
                                                                                     &visArrValid, &visArrVer);
                                }
                                else
                                {
                                    if (readIconOverlaysNow)
                                        cont = window->VisibleItemsArraySurround.ArrContainsIndex(i, &visArrValid, &visArrVer);
                                    else
                                        cont = window->VisibleItemsArraySurround.ArrContains(iconData->NameAndData,
                                                                                             &visArrValid, &visArrVer);
                                }
                                // feature 562: the icon of an extension belongs to no one file: read with the visible ones
                                if (!readIconOverlaysNow && iconData->IconKeyIsExtension())
                                    cont = TRUE;
                                if (!cont && visArrValid && visArrVer == lastVisArrVersion)
                                    skipName = TRUE;
                                else
                                {
                                    if (!visArrValid)
                                    {
                                        i = 0;
                                        selectMode = 1;
                                        //                      TRACE_I("selectMode=" << selectMode);
                                        readIconOverlaysNow = FALSE;
                                        //                      TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                                        continue;
                                    }
                                    else
                                    {
                                        if (visArrVer != lastVisArrVersion)
                                        {
                                            i = 0;
                                            lastVisArrVersion = visArrVer;
                                            selectMode = 2;
                                            //                        TRACE_I("selectMode=" << selectMode);
                                            readIconOverlaysNow = FALSE;
                                            //                        TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                                            continue;
                                        }
                                    }
                                }
                            }
                            else // selectMode == 4
                            {
                                int visArrVer;
                                if (window->VisibleItemsArray.IsArrValid(&visArrVer) && visArrVer != lastVisArrVersion)
                                {
                                    i = 0;
                                    lastVisArrVersion = visArrVer;
                                    selectMode = 2;
                                    //                    TRACE_I("selectMode=" << selectMode);
                                    readIconOverlaysNow = FALSE;
                                    //                    TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                                    continue;
                                }
                            }
                        }

                        if (!skipName)
                        {
                            if (readIconOverlaysNow) // new icons/thumbnails for the selected area (see 'selectMode') are loaded, now we read icon overlays
                            {
                                CFileData* fileData = i < window->Dirs->Count ? &window->Dirs->At(i) : &window->Files->At(i - window->Dirs->Count);
                                if (fileData->IconOverlayDone == 0 && (i > 0 || strcmp(fileData->Name, "..") != 0))
                                {
                                    fileData->IconOverlayDone = 1; // mark that this overlay was already retrieved so we don't repeat it in this cycle

                                    char fileName[SAL_FIND_NAME_U8]; // long UTF-8 names (feature 027; was MAX_PATH)
                                    DWORD fileAttrs = fileData->Attr;
                                    memcpy(fileName, fileData->Name, fileData->NameLen + 1);
                                    int minPriority = 100;
                                    if (i >= window->Dirs->Count && fileData->IsLink || // file is a link
                                        fileData->IsOffline ||                          // file or directory is offline (slow)
                                        i < window->Dirs->Count && fileData->Shared)    // directory is shared
                                    {
                                        minPriority = 9; // overlays for links, shares and slow files (offline) have priority 10, so we take only overlays with a higher priority (numerically lower than 10)
                                    }

                                    if (window->ICSleep)
                                        goto GO_SLEEP_MODE;
                                    HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                                    // let the icon be loaded from the file; the icon reader may enter sleep mode during loading
                                    *name = 0;
                                    //                    TRACE_I("Getting icon overlay index for: " << fileName << "...");
                                    SLOW_CALL_STACK_MESSAGE5("IconThreadThreadFBody::GetIconOverlayIndex(%s%s, 0x%08X, %d)",
                                                             path.Get(), fileName, fileAttrs, isGoogleDrivePath);
                                    DWORD iconOverlayIndex = ShellIconOverlays.GetIconOverlayIndex(wPath, wName, path, name,
                                                                                                   fileName, fileAttrs,
                                                                                                   minPriority, iconReadersIconOverlayIds,
                                                                                                   isGoogleDrivePath, isCloudSyncRootPath);
                                    //                    TRACE_I("Getting icon overlay index is done.");

                                    HANDLES(EnterCriticalSection(&window->ICSleepSection));
                                    if (window->ICSleep)
                                        goto GO_SLEEP_MODE; // panel already wants to switch to sleep mode

                                    CFileData* fileDataCheck = i < window->Dirs->Count ? &window->Dirs->At(i) : i < window->Files->Count + window->Dirs->Count ? &window->Files->At(i - window->Dirs->Count)
                                                                                                                                                               : NULL;
                                    if (fileData != fileDataCheck || strcmp(fileName, fileData->Name) != 0)
                                    {
                                        if (fileData != fileDataCheck)
                                            TRACE_E("IconThreadThreadFBody::GetIconOverlayIndex: PRUSER!!! (fileData != fileDataCheck)");
                                        else
                                            TRACE_E("IconThreadThreadFBody::GetIconOverlayIndex: PRUSER!!! (file name changed)");
                                    }
                                    else
                                    {
                                        BOOL redraw = fileData->IconOverlayIndex != iconOverlayIndex;
                                        fileData->IconOverlayIndex = iconOverlayIndex;

                                        int visArrVer;
                                        BOOL visArrValid;
                                        if (redraw && // the index needs to be redrawn (icon overlay changed)
                                            (window->VisibleItemsArray.ArrContainsIndex(i, &visArrValid, &visArrVer) || !visArrValid))
                                        { // if we know the item is visible or if visibility is unknown, let the index be redrawn
                                            PostMessage(window->HWindow, WM_USER_REFRESHINDEX2, i, 0);
                                        }
                                    }
                                }
                                else
                                    callWaitForObjects = FALSE; // no work -> no waiting
                            }
                            else
                            {
                                if (iconData->GetReadingDone() == 0 &&
                                    iconData->GetFlag() == wanted)
                                {
                                    iconData->SetReadingDone(1);    // mark that we have already worked with this icon so we do not try again during this cycle
                                    if (wanted == 0 || wanted == 2) // loading icons directly from a file or from a plug-in
                                    {
                                        if (!pluginFSIconsFromPlugin) // icon on disk
                                        {
                                            if (strlen(iconData->NameAndData) + (name - path) < (size_t)path.Size())
                                            {
                                                strcpy(name, iconData->NameAndData);

                                                if (window->ICSleep)
                                                    goto GO_SLEEP_MODE;
                                                HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                                                if (waitBeforeFirstReadIcon)
                                                {
                                                    waitBeforeFirstReadIcon = FALSE;
                                                    //                            TRACE_I("Waiting 500ms before reading first icon in second round to have bigger chance to succeed.");
                                                    Sleep(500); // let's pause for a moment (before the second attempt to load the icon)
                                                }

                                                // let the icon be loaded from the file; the icon reader may enter sleep mode during loading
                                                CALL_STACK_MESSAGE3("IconThreadThreadFBody::GetFileIcon(%s, %d)", path.Get(), iconSize);

                                                if (!pathIsInvalid && SalPathFitsU8(path, SAL_PATHFIT_SHELLITEM))
                                                {
                                                    //                            TRACE_I("Getting icon for: " << name << "...");
                                                    IconThreadThreadFBodyAux(path, shi, iconSize);
                                                    if (shi.hIcon == NULL)
                                                        TRACE_I("Unable to get icon from: " << path.Get());
                                                    //                            else
                                                    //                              TRACE_I("Getting icon is done.");
                                                }
                                                else
                                                {
                                                    shi.hIcon = NULL;
                                                }

                                                HANDLES(EnterCriticalSection(&window->ICSleepSection));
                                            }
                                            else
                                            {
                                                shi.hIcon = NULL;
                                                *name = 0;
                                                TRACE_I("Too long filename to get icon from: " << path.Get() << iconData->NameAndData);
                                            }
                                        }
                                        else // icon in a plug-in FS - reading cannot be interrupted (risk of PluginData being destroyed)
                                        {
                                            const CFileData* f = iconData->GetFSFileData();
                                            if (f != NULL)
                                            {
                                                shi.hIcon = window->PluginData.GetPluginIcon(f, iconSize, destroyPluginIcon);
                                                if (shi.hIcon == NULL)
                                                {
                                                    TRACE_I("Unable to get icon from FS item: " << iconData->NameAndData);
                                                }
                                            }
                                            else
                                            {
                                                shi.hIcon = NULL;
                                                TRACE_E("Unexpected error: Icon Cache doesn't contain FSFileData for item from FS with "
                                                        "pitFromPlugin icon type! Item: "
                                                        << iconData->NameAndData);
                                            }
                                        }
                                    }
                                    else
                                    {
                                        if (wanted == 3) // loading icons from the icon-location
                                        {
                                            shi.hIcon = NULL;
                                            char* nameAndData = iconData->NameAndData;
                                            int size = (int)strlen(nameAndData) + 4;
                                            size -= (size & 0x3);         // size % 4 (alignment to four bytes)
                                            char* s = nameAndData + size; // skip the alignment zeros
                                            BOOL doExtractIcons = FALSE;
                                            BOOL doLoadImage = FALSE;
                                            int index = -1;
                                            char* num = strrchr(s, ','); // icon index follows the last comma
                                            if (num != NULL)
                                            {
                                                *num = 0;
                                                index = atoi(num + 1);
                                                if (strlen(s) < MAX_PATH)
                                                {
                                                    strcpy(path, s);
                                                    doExtractIcons = TRUE;
                                                    //                            TRACE_I("ExtractIcons for: " << nameAndData << "...");
                                                }
                                                else
                                                    TRACE_I("Too long filename to get icon from: " << s << ", " << index);
                                                *num = ',';
                                            }
                                            else
                                            {
                                                if (strlen(s) < MAX_PATH)
                                                {
                                                    strcpy(path, s);
                                                    doLoadImage = TRUE;
                                                    //                            TRACE_I("LoadImage for: " << nameAndData << "...");
                                                }
                                                else
                                                    TRACE_I("Too long filename to get icon from: " << s);
                                            }

                                            if (window->ICSleep)
                                                goto GO_SLEEP_MODE;
                                            HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                                            if (waitBeforeFirstReadIcon)
                                            {
                                                waitBeforeFirstReadIcon = FALSE;
                                                //                          TRACE_I("Waiting 500ms before reading first icon in second round to have bigger chance to succeed.");
                                                Sleep(500); // take a short break before the second attempt to load the icon
                                            }

                                            if (doExtractIcons)
                                            {
                                                // load the icon from the file (ExtractIcons retrieves it by index);
                                                // the icon reader may go to sleep mode while loading
                                                CALL_STACK_MESSAGE4("IconThreadThreadFBody::ExtractIcons(%s, %d, %d, ...)", path.Get(), index, IconSizes[iconSize]);
                                                if (ExtractIcons(path, index, IconSizes[iconSize], IconSizes[iconSize], &shi.hIcon, NULL, 1, IconLRFlags) != 1)
                                                {
                                                    TRACE_I("Unable to get icon from: " << path.Get() << ", " << index);
                                                    shi.hIcon = NULL;
                                                }
                                                //                          else
                                                //                            TRACE_I("ExtractIcons is done.");
                                            }

                                            if (doLoadImage)
                                            {
                                                {
                                                    // load the icon from a file (likely .ico); the icon reader can switch to sleep mode during loading
                                                    CALL_STACK_MESSAGE2("IconThreadThreadFBody::LoadImage(%s)", path.Get());
                                                    UINT loadFlags = LR_LOADFROMFILE | IconLRFlags;
                                                    int cx = IconSizes[iconSize];
#pragma warning(suppress : 4995) // code-page call: a consumer of the icon location the code-page registry facade reads (icncache.cpp); encoding-sites-069-chose-not-to-convert
                                                    shi.hIcon = (HICON)NOHANDLES(LoadImage(NULL, path, IMAGE_ICON, cx, cx, loadFlags));
                                                    //                            TRACE_I("LoadImage " << (shi.hIcon == NULL ? "has failed, now trying ExtractIcons..." : "is done."));
                                                }
                                                if (shi.hIcon == NULL) // LoadImage failed; trying ExtractIcons as well (e.g., an icon without index from zipfldr.dll on XP: a .zip archive packed in a .7z archive)
                                                {
                                                    // let the first icon load from the file; the icon reader may enter sleep mode while loading
                                                    CALL_STACK_MESSAGE3("IconThreadThreadFBody::ExtractIcons(%s, (0), %d, ...)", path.Get(), IconSizes[iconSize]);
                                                    if (ExtractIcons(path, 0, IconSizes[iconSize], IconSizes[iconSize], &shi.hIcon, NULL, 1, IconLRFlags) != 1)
                                                    {
                                                        TRACE_I("Unable to get first icon from: " << path.Get());
                                                        shi.hIcon = NULL;
                                                    }
                                                    //                            else
                                                    //                              TRACE_I("ExtractIcons is done.");
                                                }
                                            }

                                            HANDLES(EnterCriticalSection(&window->ICSleepSection));
                                        }
                                        else // wanted == 4 or 6; loading thumbnails from a plug-in ("thumbnail loader")
                                        {
                                            shi.hIcon = NULL; // precaution against incorrect icon deallocation (none is created here)

                                            char* s = iconData->NameAndData;
                                            int len = (int)strlen(s);
                                            int size = len + 4;
                                            size -= (size & 0x3); // size % 4 (alignment to four bytes)
                                            if (iconData->GetFSFileData() != NULL) // feature 562: a file of a plug-in's file system
                                            {
                                                // the same guard as below: the listing and its plug-in data stay until the
                                                // plug-in returns, and it returns soon after ICStopWork is set
                                                if (window->ICSleep)
                                                    goto GO_SLEEP_MODE;
                                                HANDLES(EnterCriticalSection(&window->ICThumbLoadSection));
                                                HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                                                int thumbnailSize = window->GetThumbnailSize();
                                                thumbMaker.Clear(thumbnailSize);
                                                if (window->PluginData.LoadThumbnail(iconData->GetFSFileData(), thumbnailSize, thumbnailSize, &thumbMaker))
                                                {
                                                    thumbnailFlag = 5; // there is no better one: a second round would ask for the same
                                                    thumbMaker.HandleIncompleteImages();
                                                }
                                                else
                                                    thumbMaker.Clear();

                                                HANDLES(EnterCriticalSection(&window->ICSleepSection));
                                                HANDLES(LeaveCriticalSection(&window->ICThumbLoadSection));
                                            }
                                            // a plug-in may copy the name into MAX_PATH bytes (interface of the thumbnail loaders)
                                            else if (strlen(s) + (name - path) < MAX_PATH)
                                            {
                                                strcpy(name, s);

                                                // feature 064 (contract C3): do not hold ICSleepSection across the
                                                // plugin decode - path changes/refreshes must not wait for it.
                                                // ICThumbLoadSection is taken BEFORE releasing ICSleepSection so
                                                // there is no gap: SleepIconCacheThread passes through both, hence
                                                // the icon cache and the loader plugins stay alive for the whole
                                                // loop below; the ICSleep check further down discards a stale result
                                                if (window->ICSleep)
                                                    goto GO_SLEEP_MODE;
                                                HANDLES(EnterCriticalSection(&window->ICThumbLoadSection));
                                                HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                                                //                          TRACE_I("Load thumbnail for: " << name << "...");
                                                CPluginInterfaceForThumbLoaderEncapsulation** loader;
                                                loader = (CPluginInterfaceForThumbLoaderEncapsulation**)(s + size + sizeof(CQuadWord) + sizeof(FILETIME));
                                                while (*loader != NULL)
                                                {
                                                    int thumbnailSize = window->GetThumbnailSize();
                                                    thumbMaker.Clear(thumbnailSize);
                                                    CALL_STACK_MESSAGE3("IconThreadThreadFBody::LoadThumbnail(%s, %d)", path.Get(), wanted == 4);
                                                    if ((*loader)->LoadThumbnail(path, thumbnailSize, thumbnailSize, &thumbMaker, wanted == 4))
                                                    {
                                                        thumbnailFlag = wanted == 4 /* first thumbnail loading round */ ? (thumbMaker.IsOnlyPreview() ? 6 /* low-quality/smaller */ : 5 /* quality */) : 5 /* in the second round all obtained thumbnails are quality */;
                                                        thumbMaker.HandleIncompleteImages();
                                                        break; // the thumbnail may be loaded; do not try another plug-in
                                                    }
                                                    loader++; // try the next plug-in in line, it might load the thumbnail
                                                }
                                                if (*loader == NULL)
                                                    thumbMaker.Clear(); // failed thumbnail -> clean it up
                                                                        //                          TRACE_I("Load thumbnail is done.");

                                                HANDLES(EnterCriticalSection(&window->ICSleepSection));
                                                HANDLES(LeaveCriticalSection(&window->ICThumbLoadSection));
                                            }
                                            else
                                            {
                                                *name = 0;
                                                TRACE_I("Too long filename to get thumbnail from: " << path.Get() << s);
                                                thumbMaker.Clear();
                                            }
                                        }
                                    }

                                    if (window->ICSleep) // the panel wants to switch to sleep mode
                                    {
                                        thumbMaker.Clear(); // the thumbnail will no longer be needed

                                        // if this is not an icon from a plug-in that forbids icon destruction, destroy it
                                        if (shi.hIcon != NULL && (!pluginFSIconsFromPlugin || destroyPluginIcon))
                                        {
                                            ::NOHANDLES(DestroyIcon(shi.hIcon));
                                        }
                                        goto GO_SLEEP_MODE;
                                    }

                                    if (wanted <= 3) // we were obtaining an icon
                                    {
                                        if (shi.hIcon == NULL)
                                            failed = TRUE;
                                        else
                                        {
                                            if (window->IconCache->GetIcon(iconData->GetIndex(),
                                                                           &iconList, &iconListIndex))
                                            {
                                                HANDLES(EnterCriticalSection(&window->ICSectionUsingIcon));

                                                iconList->ReplaceIcon(iconListIndex, shi.hIcon);
                                                iconData->SetFlag(1); // already loaded

                                                HANDLES(LeaveCriticalSection(&window->ICSectionUsingIcon));

                                                // find the index of the item for which we loaded the icon

                                                if (pluginFSIconsFromPlugin) // pitFromPlugin: let the plug-in compare items itself (must compare with no duplicates)
                                                {
                                                    const CFileData* file = iconData->GetFSFileData();
                                                    if (file != NULL)
                                                    {
                                                        CPluginDataInterfaceEncapsulation* dataIface = &window->PluginData;
                                                        CFilesArray* arr = window->Dirs;
                                                        int z;
                                                        for (z = 0; z < arr->Count; z++)
                                                        {
                                                            if (dataIface->CompareFilesFromFS(file, &arr->At(z)) == 0)
                                                            {
                                                                PostMessage(window->HWindow, WM_USER_REFRESHINDEX, z, 0);
                                                                break;
                                                            }
                                                        }
                                                        if (z == window->Dirs->Count) // it was not a directory
                                                        {
                                                            arr = window->Files;
                                                            int j;
                                                            for (j = 0; j < arr->Count; j++)
                                                            {
                                                                if (dataIface->CompareFilesFromFS(file, &arr->At(j)) == 0)
                                                                {
                                                                    PostMessage(window->HWindow, WM_USER_REFRESHINDEX,
                                                                                window->Dirs->Count + j, 0);
                                                                    break;
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                                else if (iconData->IconKeyIsExtension()) // feature 562: any file with the extension
                                                {
                                                    int j;
                                                    for (j = 0; j < window->Files->Count; j++)
                                                    {
                                                        if (HasLowerCaseExt(window->Files->At(j).Ext, iconData->NameAndData + 1))
                                                        {
                                                            PostMessage(window->HWindow, WM_USER_REFRESHINDEX, window->Dirs->Count + j, 0);
                                                            break;
                                                        }
                                                    }
                                                }
                                                else // duplicate names are not a problem (e.g., archives where identical names cannot have different icons)
                                                {
                                                    char* name2 = iconData->NameAndData;
                                                    CFilesArray* arr = window->Dirs;
                                                    int z;
                                                    for (z = 0; z < arr->Count; z++)
                                                    {
                                                        if (strcmp(name2, arr->At(z).Name) == 0)
                                                        {
                                                            PostMessage(window->HWindow, WM_USER_REFRESHINDEX, z, 0);
                                                            break;
                                                        }
                                                    }
                                                    if (z == window->Dirs->Count) // it was not a directory
                                                    {
                                                        arr = window->Files;
                                                        int j;
                                                        for (j = 0; j < arr->Count; j++)
                                                        {
                                                            if (strcmp(name2, arr->At(j).Name) == 0)
                                                            {
                                                                PostMessage(window->HWindow, WM_USER_REFRESHINDEX,
                                                                            window->Dirs->Count + j, 0);
                                                                break;
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                            // if this is not an icon from a plug-in that forbids icon destruction, destroy it
                                            if (!pluginFSIconsFromPlugin || destroyPluginIcon)
                                            {
                                                ::NOHANDLES(DestroyIcon(shi.hIcon));
                                            }
                                        }
                                    }
                                    else // we were obtaining a thumbnail
                                    {
                                        if (thumbMaker.ThumbnailReady())
                                        {
                                            CThumbnailData* thumbnailData;
                                            if (window->IconCache->GetThumbnail(iconData->GetIndex(),
                                                                                &thumbnailData))
                                            {
                                                BOOL thumbnailCreated = FALSE;

                                                HANDLES(EnterCriticalSection(&window->ICSectionUsingThumb));
                                                thumbMaker.TransformThumbnail();
                                                if (thumbMaker.RenderToThumbnailData(thumbnailData))
                                                {
                                                    iconData->SetFlag(thumbnailFlag); // already loaded
                                                    if (thumbnailFlag == 6 /* low-quality/smaller thumbnail in the first loading round */)
                                                        iconData->SetReadingDone(0); // another round will follow, so mark as not "done"
                                                    thumbnailCreated = TRUE;
                                                }
                                                HANDLES(LeaveCriticalSection(&window->ICSectionUsingThumb));

                                                if (thumbnailCreated)
                                                {
                                                    // find the index of the file (directories have no thumbnails) for which we loaded the thumbnail
                                                    char* name2 = iconData->NameAndData;
                                                    int z;
                                                    for (z = 0; z < window->Files->Count; z++)
                                                    {
                                                        if (strcmp(name2, window->Files->At(z).Name) == 0)
                                                        {
                                                            PostMessage(window->HWindow, WM_USER_REFRESHINDEX,
                                                                        window->Dirs->Count + z, 0);
                                                            break;
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        thumbMaker.Clear(); // the thumbnail will not be needed anymore
                                    }
                                }
                                else
                                    callWaitForObjects = FALSE; // no work -> no waiting
                            }
                        }
                        else
                        {
                            someNameSkipped = TRUE;     // at least one name was skipped
                            callWaitForObjects = FALSE; // no work -> no waiting
                        }
                    }
                    else
                    {
                        // feature 064 (contract C1): the whole-listing overlay sweep is one
                        // shell call per file and used to run before the first thumbnail; in
                        // Thumbnails view defer it past the new-thumbnail phase (visible and
                        // surround overlay bands still run right away in phase 0)
                        BOOL deferOverlaysAll = readThumbnails && firstRound &&
                                                wanted == 0 && selectMode == 4;
                        if (canReadIconOverlays && !readIconOverlaysNow && !deferOverlaysAll)
                        { // now we are going to read icon overlays
                            i = 0;
                            readIconOverlaysNow = TRUE;
                            //                TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                            continue;
                        }
                        else
                        {
                            readIconOverlaysNow = FALSE;
                            //                TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                        }

                        if (!readOnlyVisibleItems && (selectMode == 2 || selectMode == 3))
                        {
                            i = 0;
                            selectMode++;
                            //                TRACE_I("selectMode=" << selectMode);
                            continue;
                        }

                        // the first icon-reading round is over, so all icon overlays are loaded -> prevent needless attempts to read them again
                        // (unless the whole-listing sweep was deferred behind the new-thumbnail
                        // phase - then it runs at the end of that phase, feature 064)
                        if (!deferOverlaysAll)
                            canReadIconOverlays = FALSE;

                        // loading order: new icons, new thumbnails, old icons, old thumbnails
                        BOOL done = FALSE; // TRUE == break, everything is loaded
                        switch (wanted)
                        {
                        case 0: // new icons have already been loaded
                        {
                            // if thumbnails should be read and this is the first round (plug-ins do not work
                            // randomly like the system, so if they fail the first time they will never load), read
                            // new thumbnails (wanted == 4)
                            if (readThumbnails && firstRound)
                                wanted = 4;
                            else
                                wanted = 2; // otherwise reload old (inherited) icons
                            break;
                        }

                        case 3: // icons given by their icon-location have already been loaded
                        {
                            // feature 562: a plug-in's file system can have thumbnails too
                            if (readThumbnails && firstRound && window->Is(ptPluginFS))
                                wanted = 4;
                            else
                                done = TRUE;
                            break;
                        }

                        case 4: // new thumbnails have already been loaded
                        {
                            // reload old (inherited) icons; a plug-in's file system has none here, its low-quality thumbnails follow
                            wanted = window->Is(ptPluginFS) ? 6 : 2;
                            break;
                        }

                        case 2: // old icons have already been loaded
                        {
                            if (readThumbnails && firstRound)
                                wanted = 6; // reload old (inherited + low-quality/smaller) thumbnails
                            else
                                done = TRUE;
                            break;
                        }

                        default:
                            done = TRUE;
                            break;
                        }
                        if (done)
                            break; // finished - wanted 0 and 2 or 0, 4, 2 and 6 or just 3 or 3, 4 and 6 or -1 (error)

                        //              TRACE_I("wanted=" << wanted);

                        if (selectMode == 4)
                        {
                            i = 0;
                            selectMode = 2;
                            //                TRACE_I("selectMode=" << selectMode);
                            readIconOverlaysNow = FALSE;
                            //                TRACE_I("readIconOverlaysNow=" << readIconOverlaysNow);
                            continue;
                        }

                        i = -1;                     // ensure 'i' becomes zero
                        callWaitForObjects = FALSE; // no work -> no waiting
                    }

                    i++;
                    if (callWaitForObjects)
                    {
                        wait = WaitForMultipleObjects(2, handles, FALSE, 0);
                        // we will not ignore the "work" signal because each "sleep->wake-up" means starting work from the beginning
                        if (wait != WAIT_TIMEOUT)
                            break; // process the wait event
                    }
                    // else wait = WAIT_TIMEOUT;  // needless, wait is already WAIT_TIMEOUT
                }
                repeatedRound = FALSE;

                if (wait == WAIT_TIMEOUT && readOnlyVisibleItemsDueToUMI)
                { // not all icons may be loaded due to priority given to usermenu icons (read before icons outside the visible area)
                    if (UserMenuIconBkgndReader.IsReadingIcons())
                    {
                        //              TRACE_I("Visible icons done, giving priority to usermenu icons...");
                        while (1)
                        {
                            if (window->ICSleep)
                                goto GO_SLEEP_MODE;
                            HANDLES(LeaveCriticalSection(&window->ICSleepSection));

                            wait = WaitForMultipleObjects(2, handles, FALSE, 100); // give some time for usermenu icon loading

                            HANDLES(EnterCriticalSection(&window->ICSleepSection));
                            if (window->ICSleep)
                                goto GO_SLEEP_MODE; // the panel already wants to switch to sleep mode

                            if (wait != WAIT_TIMEOUT)
                            {
                                //                  TRACE_I("Handling event...");
                                break; // process the wait event
                            }
                            int visArrVer; // check if the visible area changed; if so we must start reading icons again
                            if (someNameSkipped && window->VisibleItemsArray.IsArrValid(&visArrVer) && visArrVer != lastVisArrVersion)
                            {
                                //                  TRACE_I("Change of visible items array...");
                                break;
                            }
                            if (!UserMenuIconBkgndReader.IsReadingIcons())
                            {
                                //                  TRACE_I("Usermenu icons done...");
                                break; // if usermenu icons are already done, read the remaining icons in the panel
                            }
                        }
                    }
                    if (wait == WAIT_TIMEOUT) // reason to retry reading icons (visible area change or usermenu icons finished)
                    {
                        if (!UserMenuIconBkgndReader.IsReadingIcons()) // if usermenu icons are done, read icons outside the visible area
                        {
                            //                if (someNameSkipped) TRACE_I("Usermenu icons done, going to read the rest of icons in panel...");
                            readOnlyVisibleItems = FALSE;
                            readOnlyVisibleItemsDueToUMI = FALSE;
                        }
                        //              else
                        //                if (someNameSkipped) TRACE_I("Going to reread visible icons in panel...");
                        if (someNameSkipped)
                        {
                            repeatedRound = TRUE; // an extra round (we do not want to read icon overlays again)
                            goto SECOND_ROUND;
                        }
                        //              else
                        //                TRACE_I("All items in panel are visible, so no reason to reread icons...");
                    }
                }

                if (wait == WAIT_TIMEOUT) // work is done -> notify the main thread
                {
                    if (window->Is(ptDisk) && failed && firstRound)
                    {                                   // try again (not all icons were loaded)
                        firstRound = FALSE;             // only one extra round
                        waitBeforeFirstReadIcon = TRUE; // prevent immediate rereading (low chance of success)
                                                        //              TRACE_I("Going to second round of reading (some icons have not been read in the first round).");
                        goto SECOND_ROUND;
                        // postRefresh = TRUE;
                    }
                    else
                        firstRound = TRUE;

                    //            TRACE_I("Stop reading.");
                    // send a notification that icon reading in the panel has finished
                    if (window->HWindow == NULL ||
                        !PostMessage(window->HWindow, WM_USER_ICONREADING_END, 0, 0))
                    { // something failed ("always false"), set IconCacheValid = TRUE here
                        window->IconCacheValid = TRUE;
                    }

                    //            if (window->HWindow != NULL)  // continuous repainting is enough
                    //              InvalidateRect(window->HWindow, NULL, TRUE);
                }
                else
                {

                GO_SLEEP_MODE:

                    // interruption (sleep icon cache thread, new work, or terminate)
                    firstRound = TRUE;
                    //            TRACE_I("Reading terminated.");
                }

                window->ICWorking = FALSE;
            }
            else if (wait == WAIT_TIMEOUT && !window->ICStopWork) // low memory (feature 525): the reading ends with nothing read
            {
                if (window->HWindow == NULL ||
                    !PostMessage(window->HWindow, WM_USER_ICONREADING_END, 0, 0))
                    window->IconCacheValid = TRUE;
            }

            window->ICSleep = FALSE;
            HANDLES(LeaveCriticalSection(&window->ICSleepSection));

            /*    // replaced with goto SECOND_ROUND (reading the entire directory again freezes on network drives)
        if (postRefresh)  // moved Sleep(500) out of the critical section—it was freezing unnecessarily...
        {
          HANDLES(EnterCriticalSection(&TimeCounterSection));  // take the time when a refresh is needed
          int t1 = MyTimeCounter++;
          HANDLES(LeaveCriticalSection(&TimeCounterSection));
          Sleep(500);  // a short breather
          PostMessage(window->HWindow, WM_USER_REFRESH_DIR, 0, t1);
        }
*/

            break;
        }

        default: // terminate
        {
            run = FALSE;
            break;
        }
        }
    }

    ShellIconOverlays.ReleaseIconReadersIconOverlayIds(iconReadersIconOverlayIds);

    OleUninitialize();

    TRACE_I("End");
    return 0;
}

unsigned IconThreadThreadFEH(void* param)
{
    CALL_STACK_MESSAGE_NONE
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return IconThreadThreadFBody(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread IconReader: calling ExitProcess(1).");
        //    ExitProcess(1);
        TerminateProcess(GetCurrentProcess(), 1); // harder exit (this call still performs some operations)
        return 1;
    }
#endif // CALLSTK_DISABLE
}

DWORD WINAPI IconThreadThreadF(void* param)
{
    CALL_STACK_MESSAGE_NONE
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    return IconThreadThreadFEH(param);
}

CFilesWindow::CFilesWindow(CMainWindow* parent)
    : Columns(20, 10), ColumnsTemplate(20, 10), VisibleItemsArray(FALSE), VisibleItemsArraySurround(TRUE)
{
    CALL_STACK_MESSAGE1("CFilesWindow::CFilesWindow()");
    NarrowedNameColumn = FALSE;
    FullWidthOfNameCol = 0;
    WidthOfMostOfNames = 0;
    ColumnsTemplateIsForDisk = FALSE; // just initialization; set later in BuildColumnsTemplate()
    StopThumbnailLoading = FALSE;
    UserWorkedOnThisPath = FALSE;
    DiskDirCaseSensitive = FALSE;

    UnpackedAssocFiles.SetPanel(this);
    QuickRenameWindow.SetPanel(this);

    FilesMap.SetPanel(this);
    ScrollObject.SetPanel(this);
    HiddenDirsFilesReason = 0;
    HiddenDirsCount = HiddenFilesCount = 0;
    IconCacheValid = FALSE;
    InactWinOptimizedReading = FALSE;
    WaitBeforeReadingIcons = 0;
    WaitOneTimeBeforeReadingIcons = 0;
    EndOfIconReadingTime = GetTickCount() - 10000;
    ICEventTerminate = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    ICEventWork = HANDLES(CreateEvent(NULL, FALSE, FALSE, NULL));
    ICSleep = FALSE;
    ICWorking = FALSE;
    ICStopWork = FALSE;
    HANDLES(InitializeCriticalSection(&ICSleepSection));
    HANDLES(InitializeCriticalSection(&ICSectionUsingIcon));
    HANDLES(InitializeCriticalSection(&ICSectionUsingThumb));
    HANDLES(InitializeCriticalSection(&ICThumbLoadSection));
    DWORD ThreadID;
    IconCacheThread = NULL;
    if (ICEventTerminate != NULL && ICEventWork != NULL)
        IconCacheThread = HANDLES(CreateThread(NULL, 0, IconThreadThreadF, this, 0, &ThreadID));
    if (ICEventTerminate == NULL ||
        ICEventWork == NULL ||
        IconCacheThread == NULL)
    {
        TRACE_E("Unable to start icon-reader thread.");
        IconCache = NULL;
    }
    else
    {
        //    SetThreadPriority(IconCacheThread, THREAD_PRIORITY_IDLE); // loading then fails
        IconCache = new CIconCache();
    }

    OpenedDrivesList = NULL;

    Parent = parent;
    ViewTemplate = &parent->ViewTemplates.Items[2]; // detailed view
    BuildColumnsTemplate();
    CopyColumnsTemplateToColumns();
    ListBox = NULL;
    StatusLine = NULL;
    DirectoryLine = NULL;
    StatusLineVisible = TRUE;
    DirectoryLineVisible = TRUE;
    HeaderLineVisible = TRUE;

    SortType = stName;
    ReverseSort = FALSE;
    SortedWithRegSet = FALSE;    // initial state doesn't matter; set in SortDirectory()
    SortedWithDetectNum = FALSE; // initial state doesn't matter; set in SortDirectory()
    LastFocus = INT_MAX;
    SetValidFileData(VALID_DATA_ALL);
    AutomaticRefresh = TRUE;
    NextFocusName[0] = 0;
    DontClearNextFocusName = FALSE;
    LastRefreshTime = 0;
    FilesActionInProgress = FALSE;
    CanDrawItems = TRUE;
    FileBasedCompression = FALSE;
    FileBasedEncryption = FALSE;
    SupportACLS = FALSE;
    DeviceNotification = NULL;
    ContextMenu = NULL;
    ContextSubmenuNew = new CMenuNew;
    UseSystemIcons = FALSE;
    UseThumbnails = FALSE;
    NeedRefreshAfterEndOfSM = FALSE;
    RefreshAfterEndOfSMTime = 0;
    PluginFSNeedRefreshAfterEndOfSM = FALSE;
    SmEndNotifyTimerSet = FALSE;
    RefreshDirExTimerSet = FALSE;
    RefreshDirExLParam = 0;
    InactiveRefreshTimerSet = FALSE;
    InactRefreshLParam = 0;
    LastInactiveRefreshStart = LastInactiveRefreshEnd = 0;
    TreeRefreshTimerSet = FALSE; // feature 454
    TreeExpanderClicked = FALSE;
    TreeRefreshLParam = 0;
    TreeLastRefreshEnd = TreeLastRefreshMs = 0;
    TreePrevRefreshMs = SAL_TREE_NO_REFRESH;
    BkgndCheckRunning = FALSE; // feature 372
    BkgndCheckWanted = 0;
    BkgndCheckGen = 0;
    BkgndCheckPath = NULL;
    BkgndCheckStartTime = 0;
    AutoRefreshVerifyTimerSet = FALSE;

    NeedRefreshAfterIconsReading = FALSE;
    RefreshAfterIconsReadingTime = 0;

    // feature 078: the browsing history belongs to the first tab; the panel
    // pointer always refers to the active tab's history
    TabStrip = NULL;
    {
        CSalTabRecord* rec = new CSalTabRecord; // feature 525: 196 KB, never on the stack
        CPanelTab* tab = NULL;
        if (rec != NULL)
        {
            SalTabRecordInit(rec);
            tab = Tabs.Add(*rec, -1);
            delete rec;
        }
        else
            TRACE_E(LOW_MEMORY);
        PathHistory = (tab != NULL) ? tab->PathHistory : NULL;
    }

    DontDrawIndex = -1;
    DrawOnlyIndex = -1;

    FocusFirstNewItem = FALSE;

    ExecuteAssocEvent = HANDLES(CreateEvent(NULL, TRUE, FALSE, NULL));
    AssocUsed = FALSE;

    FilterEnabled = FALSE;
    Filter.SetMasksString("*.*");
    int errPos;
    Filter.PrepareMasks(errPos);

    QuickSearchMode = FALSE;
    CaretHeight = 1; // dummy
    QFMode = FALSE;  // feature 244
    QFActive = FALSE;
    QFFullDirs = NULL;
    QFFullFiles = NULL;
    QFDirMap = NULL;
    QFFileMap = NULL;
    QFTotalCount = 0;
    QFMatchStart = QFMatchEnd = 0;
    QFTintBk = 0;
    QFTintBrush = NULL;
    QFKeys = NULL;
    QFKeysCount = 0;
    QFDirLineShown = FALSE;
    QFPaintDeferred = FALSE; // feature 376
    QuickSearch[0] = 0;
    QuickSearchMask[0] = 0;
    SearchIndex = INT_MAX;
    FocusedIndex = 0;
    FocusVisible = FALSE;

    DropTargetIndex = -1;
    SingleClickIndex = -1;
    SingleClickAnchorIndex = -1;
    GetCursorPos(&OldSingleClickMousePos);

    TrackingSingleClick = FALSE;
    DragBox = FALSE;
    DragBoxVisible = FALSE;
    ScrollingWindow = FALSE;

    SkipCharacter = FALSE;
    SkipSysCharacter = FALSE;

    //  ShiftSelect = FALSE;
    DragSelect = FALSE;
    BeginDragDrop = FALSE;
    DragDropLeftMouseBtn = FALSE;
    BeginBoxSelect = FALSE;
    PersistentTracking = FALSE;

    TrackingSingleClick = 0;

    CutToClipChanged = FALSE;

    PerformingDragDrop = FALSE;

    GetPluginIconIndex = InternalGetPluginIconIndex;

    EnumFileNamesSourceUID = -1;

    TemporarilySimpleIcons = FALSE;
    NumberOfItemsInCurDir = 0;

    NeedIconOvrRefreshAfterIconsReading = FALSE;
    LastIconOvrRefreshTime = GetTickCount() - ICONOVR_REFRESH_PERIOD;
    IconOvrRefreshTimerSet = FALSE;

    TreeWanted = FALSE; // feature 454
    TreeGoneNote = tgnNone; // feature 565
    Tree = NULL;
    TreeRowToItem = NULL;
    TreeItemToRow = NULL;
    TreeRowsCount = 0;
    TreeRowsDirs = NULL;
    TreeRowsFiles = NULL;
    TreeRowsValid = FALSE;
    TreeChangingArrays = FALSE;
    SnoopRecursive = FALSE;
    TreeListingDepth = 0;
    SnoopSubtreeRefused = FALSE;
}

CFilesWindow::~CFilesWindow()
{
    CALL_STACK_MESSAGE1("CFilesWindow::~CFilesWindow()");
    free(BkgndCheckPath); // feature 372
    BkgndCheckPath = NULL;
    TreeFree(); // feature 454

    if (QFActive) // feature 244: WM_DESTROY ended the view; this only keeps the full listing for the ancestor to free
    {
        TRACE_E("CFilesWindow::~CFilesWindow(): unexpected filtered view");
        delete Dirs; // the visible arrays own nothing
        delete Files;
        delete QFDirMap;
        delete QFFileMap;
        Dirs = QFFullDirs;
        Files = QFFullFiles;
        QFActive = FALSE;
    }
    if (QFTintBrush != NULL)
        HANDLES(DeleteObject(QFTintBrush));
    QFFreeKeys();

    if (DeviceNotification != NULL)
        TRACE_E("CFilesWindow::~CFilesWindow(): unexpected situation: DeviceNotification != NULL");

    ClearHistory();

    PathHistory = NULL; // feature 078: owned by the tabs, deleted with them

    if (IconCacheThread != NULL)
    {
        SetEvent(ICEventTerminate); // icon reader, terminate yourself!
        if (WaitForSingleObject(IconCacheThread, 1000) == WAIT_TIMEOUT)
        { // it has one second to exit gracefully, then a kill is necessary (the window is being deallocated)
            TRACE_E("Terminating Icon Thread");
            CallStk_TerminateThread(IconCacheThread, 666);
            WaitForSingleObject(IconCacheThread, INFINITE); // wait until the thread really ends; sometimes it takes quite a while
        }
        HANDLES(CloseHandle(IconCacheThread));
    }

    HANDLES(DeleteCriticalSection(&ICSectionUsingThumb));
    HANDLES(DeleteCriticalSection(&ICThumbLoadSection));
    HANDLES(DeleteCriticalSection(&ICSectionUsingIcon));
    HANDLES(DeleteCriticalSection(&ICSleepSection));
    if (ICEventTerminate != NULL)
        HANDLES(CloseHandle(ICEventTerminate));
    if (ICEventWork != NULL)
        HANDLES(CloseHandle(ICEventWork));

    if (IconCache != NULL)
        delete IconCache;
    if (ContextSubmenuNew != NULL)
        delete ContextSubmenuNew;
    if (ExecuteAssocEvent != NULL)
        HANDLES(CloseHandle(ExecuteAssocEvent));
}

void CFilesWindow::ClearHistory()
{
    int i; // feature 078: every tab has its own history
    for (i = 0; i < Tabs.Count(); i++)
    {
        CPanelTab* tab = Tabs.At(i);
        if (tab != NULL && tab->PathHistory != NULL)
            tab->PathHistory->ClearHistory();
    }
    // feature 312: the closed tabs Reopen Closed Tab keeps are history too (their folders, focused
    // and selected names, their own Back/Forward lists) - Clear History forgets them whole
    Tabs.ClearClosed();
    if (PathHistory != NULL && (Tabs.Active() == NULL || Tabs.Active()->PathHistory != PathHistory))
        PathHistory->ClearHistory();

    OldSelection.Clear();
}

void CFilesWindow::SleepIconCacheThread()
{
    CALL_STACK_MESSAGE1("CFilesWindow::SleepIconCacheThread()");
    ICSleep = TRUE;          // to interrupt the icon-reading loop (ICSleepSection may not be left at all)
    ICStopWork = TRUE;       // to interrupt the icon-reading loop if ICStopWork has already been processed
    ResetEvent(ICEventWork); // to interrupt the icon-reading loop if ICStopWork has not been processed yet
    // wait until the icon reader enters a part where sleep mode is possible
    HANDLES(EnterCriticalSection(&ICSleepSection));
    ICSleep = ICWorking; // TRUE only if the icon reader is stuck in SHGetFileInfo
    HANDLES(LeaveCriticalSection(&ICSleepSection));
    // a plugin LoadThumbnail call may still be in flight with ICSleepSection
    // released (feature 064, contract C3); pass through its guard so callers
    // (IconCache release, plugin unload) never tear data down under a running
    // decode - ICStopWork above makes the decode cancel quickly
    HANDLES(EnterCriticalSection(&ICThumbLoadSection));
    HANDLES(LeaveCriticalSection(&ICThumbLoadSection));
}

void CFilesWindow::WakeupIconCacheThread()
{
    CALL_STACK_MESSAGE_NONE
    ICStopWork = FALSE;    // so that the work is not interrupted right from the start
    SetEvent(ICEventWork); // switch to work mode without waiting for a response
    MSG msg;               // remove any WM_USER_ICONREADING_END that would set IconCacheValid = TRUE
    while (PeekMessage(&msg, HWindow, WM_USER_ICONREADING_END, WM_USER_ICONREADING_END, PM_REMOVE))
        ;
}

BOOL CFilesWindow::CheckAndRestorePath(const char* path)
{
    CALL_STACK_MESSAGE2("CFilesWindow::CheckAndRestorePath(%s)", path);

    // we will not test network paths if we have just accessed them
    BOOL tryNet = (!Is(ptDisk) && !Is(ptZIPArchive)) || !HasTheSameRootPath(path, GetPath());

    return SalCheckAndRestorePath(HWindow, path, tryNet);
}

BOOL CFilesWindow::CanUnloadPlugin(HWND parent, CPluginInterfaceAbstract* plugin)
{
    CALL_STACK_MESSAGE1("CFilesWindow::CanUnloadPlugin()");

    if (Is(ptDisk))
    {
        if (UseThumbnails && // thumbnails are being loaded
            !IconCacheValid) // the icon reader has not finished loading yet
        {
            CPluginData* p = Plugins.GetPluginData(plugin);
            if (p != NULL) // "always true"
            {
                if (p->ThumbnailMasks.GetMasksString()[0] != 0)
                { // this plugin provides thumbnails—we aren't sure whether
                    // it also serves this panel, so we must stop reading icons
                    SleepIconCacheThread();
                    p->ThumbnailMasksDisabled = TRUE; // during plugin unload/remove this plugin cannot be used to load thumbnails
                    StopThumbnailLoading = TRUE;      // in case WakeupIconCacheThread is called; icon-cache data about "thumbnail loaders" can't be used
                    UseThumbnails = FALSE;            // prevent an unwanted icon-reader wake-up (WakeupIconCacheThread())
                    if (!CriticalShutdown)
                    {
                        HANDLES(EnterCriticalSection(&TimeCounterSection));
                        int t1 = MyTimeCounter++;
                        HANDLES(LeaveCriticalSection(&TimeCounterSection));
                        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1); // ensure the icon cache is refilled (ideally after the plug-in unload/remove)
                    }
                }
            }
            else
                TRACE_E("CFilesWindow::CanUnloadPlugin(): Unexpected situation!");
        }
    }
    else
    {
        BOOL used = FALSE;
        if ((Is(ptZIPArchive) || Is(ptPluginFS)) &&
            PluginData.NotEmpty() && PluginData.GetPluginInterface() == plugin)
            used = TRUE;
        else
        { // a filesystem may not use PluginData, so we must also check PluginFS
            if (Is(ptPluginFS) && GetPluginFS()->NotEmpty() &&
                GetPluginFS()->GetPluginInterface() == plugin)
                used = TRUE;
            else
            {
                if (Is(ptZIPArchive))
                { // an archive may not use PluginData, therefore we must also test archive associations
                    // this part matters only when shutting Salamander down—otherwise the plug-in
                    // could unload while the archiver is still in use (each archiver function loads the plug-in)
                    // NOTE: icon overlays from the plug-in are an exception; after unload they would stop drawing
                    //       (the plug-in's overlay table is released during unload)
                    int format = PackerFormatConfig.PackIsArchive(GetZIPArchive());
                    if (format != 0) // found a supported archive
                    {
                        format--;
                        CPluginData* data;
                        int index = PackerFormatConfig.GetUnpackerIndex(format);
                        if (index < 0) // view: is this internal processing (plug-in)?
                        {
                            data = Plugins.Get(-index - 1);
                            if (data != NULL && data->GetPluginInterface()->GetInterface() == plugin)
                                used = TRUE;
                        }
                        if (PackerFormatConfig.GetUsePacker(format)) // has an editor?
                        {
                            index = PackerFormatConfig.GetPackerIndex(format);
                            if (index < 0) // is this internal processing (plug-in)?
                            {
                                data = Plugins.Get(-index - 1);
                                if (data != NULL && data->GetPluginInterface()->GetInterface() == plugin)
                                    used = TRUE;
                            }
                        }
                    }
                }
            }
        }
        if (used)
        {
            if (Is(ptZIPArchive) || Is(ptPluginFS)) // archive -> just leave it; plug-in FS -> return to the last disk path
            {
                CSalMaxPathBuffer path; // long-path capable (feature 004), on the heap (feature 525)
                if (path.Get() == NULL)
                {
                    TRACE_E(LOW_MEMORY);
                    return FALSE; // the plug-in is still in use
                }
                strcpy(path, GetPath());

                DWORD err, lastErr;
                BOOL pathInvalid, cut;
                BOOL tryNet = FALSE; // no more network delays, unnecessary...
                if (SalCheckAndRestorePathWithCut(HWindow, path, tryNet, err, lastErr, pathInvalid, cut, TRUE))
                { // switch to a path that should load without issues
                    ChangePathToDisk(parent, path, -1, NULL, NULL, TRUE, TRUE, FALSE, NULL, FALSE, FSTRYCLOSE_UNLOADCLOSEFS);
                }
                else // the original path (or its subpath) is inaccessible -> switching to a fixed drive (cannot call
                     // ChangePathToDisk directly, because it would display an error like "X: not ready")
                {
                    ChangeToRescuePathOrFixedDrive(parent, NULL, TRUE, TRUE, FSTRYCLOSE_UNLOADCLOSEFS);
                }
                if (!Is(ptDisk))
                {
                    return FALSE; // switching to a disk path failed; unload is not possible
                }
            }
        }
    }
    return TRUE;
}

void CFilesWindow::RedrawFocusedIndex()
{
    CALL_STACK_MESSAGE1("CFilesWindow::RedrawFocusedIndex()");
    RedrawIndex(FocusedIndex);
}

void CFilesWindow::DirectoryLineSetText()
{
    CALL_STACK_MESSAGE1("CFilesWindow::DirectoryLineSetText()");
    CSalMaxPathBuffer fsPath;  // plugin-FS branch only (feature 528: any length)
    CSalPathBuf archivePath;   // archive + in-archive path may both be long (feature 004)
    const char* path = NULL;
    if (Is(ptZIPArchive))
    {
        BOOL ok = archivePath.Set(GetZIPArchive());
        if (ok && GetZIPPath()[0] != 0)
        {
            if (GetZIPPath()[0] != '\\')
                ok = archivePath.Append("\\");
            if (ok)
                ok = archivePath.Append(GetZIPPath());
        }
        path = ok ? archivePath.Get() : GetZIPArchive();
        PathHistory->AddPath(1, GetZIPArchive(), GetZIPPath(), NULL, NULL);
    }
    else
    {
        if (Is(ptDisk))
        {
            PathHistory->AddPath(0, GetPath(), NULL, NULL, NULL);
            path = GetPath();
        }
        else
        {
            if (Is(ptPluginFS))
            {
                if (fsPath.Get() == NULL)
                {
                    TRACE_E(LOW_MEMORY);
                    return;
                }
                if (GetPluginFS()->NotEmpty() && GetPluginFS()->GetCurrentFullPath(fsPath, fsPath.Size()))
                {
                    PathHistory->AddPath(2, GetPluginFS()->GetPluginFSName(),
                                         fsPath.Get() + strlen(GetPluginFS()->GetPluginFSName()) + 1,
                                         GetPluginFS()->GetInterface(), GetPluginFS());
                }
                else // no path, or longer than a path can be: the name of the file system only, never a cut path
                    _snprintf_s(fsPath.Get(), fsPath.Size(), _TRUNCATE, "%s:", GetPluginFS()->GetPluginFSName());
                path = fsPath;
            }
        }
    }

    if (path == NULL)
        return;

    if (FilterEnabled)
    {
        // feature 011 / 097: the location may be long (an archive name + the path inside it can pass
        // SAL_MAX_PATH_UTF8); feature 498: the filter is shown whole (up to MAX_GROUPMASK - 1 bytes;
        // it was cut at MAX_PATH - 1, possibly inside a UTF-8 character) - saldirlinefilter.h
        int pathLen = 0;
        struct CBufFree
        {
            char* P;
            ~CBufFree() { free(P); }
        } bufFree = {SalDirLineWithFilterAlloc(path, Filter.GetMasksString(), Is(ptPluginFS) != FALSE, &pathLen)};
        char* buf = bufFree.P;
        if (buf == NULL)
        {
            TRACE_E(LOW_MEMORY);
            DirectoryLine->SetText(path);
            return;
        }
        QFSetDirLineText(buf, pathLen); // feature 244: the running search after the path
    }
    else
    {
        QFSetDirLineText(path, -1);
    }

    // feature 078: the active tab shows what the panel shows (its title follows)
    CPanelTab* tab = Tabs.Active();
    if (tab != NULL)
    {
        GetGeneralPath(tab->Location, SAL_TAB_LOCATION_MAX, TRUE);
        tab->IconKind = SAL_TAB_KIND_UNKNOWN; // feature 404: the icon follows the location
        UpdateTabStrip();
    }
}

void CFilesWindow::SelectUnselect(BOOL forceIncludeDirs, BOOL select, BOOL showMaskDlg)
{
    CALL_STACK_MESSAGE4("CFilesWindow::SelectUnselect(%d, %d, %d)", forceIncludeDirs, select, showMaskDlg);
    if (showMaskDlg)
    {
        BeginStopRefresh(); // snooper takes a break
    }
    if (!showMaskDlg || CSelectDialog(HLanguage, select ? IDD_SELECTMASK : IDD_DESELECTMASK,
                                      select ? IDD_SELECTMASK : IDD_DESELECTMASK /* helpID */,
                                      HWindow, MainWindow->SelectionMask)
                                .Execute() == IDOK)
    {
        BOOL includeDirs = Configuration.IncludeDirs | forceIncludeDirs;
        const char* maskStr = showMaskDlg ? MainWindow->SelectionMask : "*.*";
        CMaskGroup mask(maskStr);
        int err;
        if (mask.PrepareMasks(err))
        {
            int dirsCount = Dirs->Count;
            int count = dirsCount + Files->Count;
            int start;
            if (Dirs->Count > 0 && strcmp(Dirs->At(0).Name, "..") == 0)
                start = 1;
            else
                start = 0;
            int i = includeDirs ? start : Dirs->Count;
            BOOL changed = FALSE;
            BOOL tree = IsTreeActive(); // feature 454 (FR-032): the focused row's folder only
            if (tree && select && TreeConfineSelection(FocusedIndex))
                changed = TRUE;
            for (; i < count; i++)
            {
                CFileData* d = (i < dirsCount) ? &Dirs->At(i) : &Files->At(i - dirsCount);
                if (tree && select && !TreeInFocusFolder(i)) // unselecting: wherever the selection is (review 5)
                    continue;
                CFileData treeTmp;
                CFileData* md = TreeDisplayData(d, &treeTmp); // the mask matches the item's own name
                if (!showMaskDlg || mask.AgreeMasks(md->Name, i < dirsCount ? NULL : md->Ext)) // in the case of *.* we will not call agree mask
                {
                    SetSel(select, d);
                    changed = TRUE;
                }
            }
            if (changed)
            {
                PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
                RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
            }
            else
                SalMessageBox(HWindow, LoadStrU8(IDS_NOMATCHESFOUND), LoadStrU8(IDS_INFOTITLE),
                              MB_OK | MB_ICONINFORMATION);
        }
    }
    if (showMaskDlg)
    {
        UpdateWindow(MainWindow->HWindow);
        EndStopRefresh(); // the snooper starts again now
    }
}

void CFilesWindow::InvertSelection(BOOL forceIncludeDirs)
{
    CALL_STACK_MESSAGE2("CFilesWindow::InvertSelection(%d)", forceIncludeDirs);
    BOOL includeDirs = Configuration.IncludeDirs | forceIncludeDirs;
    int count = GetSelCount();
    int firstIndex = 0;
    if (includeDirs)
    {
        if (Dirs->Count > 0 && strcmp(Dirs->At(0).Name, "..") == 0)
            firstIndex = 1;
    }
    else
    {
        firstIndex = Dirs->Count;
    }

    int lastIndex = Dirs->Count + Files->Count - 1;
    if (firstIndex <= lastIndex)
    {
        BOOL tree = IsTreeActive(); // feature 454 (FR-032): the focused row's folder only
        if (tree)
            TreeConfineSelection(FocusedIndex);
        int i;
        for (i = firstIndex; i <= lastIndex; i++)
        {
            if (tree && !TreeInFocusFolder(i))
                continue;
            CFileData* item = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            SetSel(item->Selected != 1, item);
        }
        RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
        PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
    }
}

void CFilesWindow::SelectUnselectByFocusedItem(BOOL select, BOOL byName)
{
    CALL_STACK_MESSAGE3("CFilesWindow::SelectUnselectByFocusedItem(%d, %d)", select, byName);
    if (FocusedIndex >= 0 && FocusedIndex < Dirs->Count + Files->Count)
    {

        //    if (!byName && FocusedIndex < Dirs->Count)
        //    {
        //
        //    }

        BOOL isDir = FocusedIndex < Dirs->Count;
        const CFileData* focusedItem = isDir ? &Dirs->At(FocusedIndex) : &Files->At(FocusedIndex - Dirs->Count);

        int firstIndex = 0;
        if (Configuration.IncludeDirs)
        {
            if (Dirs->Count > 0 && strcmp(Dirs->At(0).Name, "..") == 0)
                firstIndex = 1;
        }
        else
        {
            firstIndex = Dirs->Count;
        }
        int lastIndex = Dirs->Count + Files->Count - 1;
        int lastSelectdCount = SelectedCount;
        // feature 454 (FR-032): in a tree the focused row's folder only, compared by own names
        BOOL tree = IsTreeActive();
        if (tree && select)
            TreeConfineSelection(FocusedIndex);
        CFileData focusTmp;
        focusedItem = TreeDisplayData((CFileData*)focusedItem, &focusTmp);
        const char* focusedStr = byName ? focusedItem->Name : (isDir ? "" : focusedItem->Ext);
        int focusedLen = byName ? (isDir ? focusedItem->NameLen : (int)(focusedItem->Ext - focusedItem->Name)) : (isDir ? 0 : (int)lstrlen(focusedItem->Ext));
        if (!isDir && byName && *focusedItem->Ext != 0)
            focusedLen--; // skip '.'
        int i;
        for (i = firstIndex; i <= lastIndex; i++)
        {
            BOOL itemIsDir = i < Dirs->Count;
            if (tree && select && !TreeInFocusFolder(i)) // unselecting: wherever the selection is (review 5)
                continue;
            CFileData* realItem = itemIsDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            CFileData itemTmp;
            CFileData* item = TreeDisplayData(realItem, &itemTmp);
            const char* str = byName ? item->Name : (itemIsDir ? "" : item->Ext);
            int len = byName ? (itemIsDir ? item->NameLen : (int)(item->Ext - item->Name)) : (itemIsDir ? 0 : (int)lstrlen(item->Ext));
            if (!itemIsDir && byName && *item->Ext != 0)
                len--; // skip '.'
            // feature 092: the same name / the same extension by the file system's rule (the
            // pieces end at character boundaries, so each is a string of its own)
            if (SalNameEqualOrdinalCI(str, len, focusedStr, focusedLen))
                SetSel(select, realItem);
        }
        if (SelectedCount != lastSelectdCount)
        {
            RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
        }
    }
}

void CFilesWindow::StoreGlobalSelection()
{
    CALL_STACK_MESSAGE1("CFilesWindow::StoreGlobalSelection()");
    int count = GetSelCount();
    if (count != 0)
    {
        BeginStopRefresh(); // snooper takes a break

        BOOL clipboard = FALSE;
        CSaveSelectionDialog dlg(HWindow, &clipboard);
        if (dlg.Execute() == IDOK)
        {
            int totalCount = Dirs->Count + Files->Count;
            if (clipboard)
            {
                // we should put the list on the clipboard

                // compute the required buffer size (name1CRLFname2CRLF...nameNCRLF)
                DWORD size = 0;
                int i;
                for (i = 0; i < totalCount; i++)
                {
                    CFileData* f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                    if (f->Selected)
                        size += f->NameLen - TreeNameSkip(f) + 2; // nameCRLF (feature 454: the own name)
                }
                if (size > 0)
                {
                    char* buff = (char*)malloc(size);
                    if (buff != NULL)
                    {
                        char* p = buff;
                        for (i = 0; i < totalCount; i++)
                        {
                            CFileData* f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                            if (f->Selected)
                            {
                                // feature 454 (FR-032): the own name - a selection is in one folder and
                                // is restored there by its own names
                                int skip = TreeNameSkip(f);
                                memcpy(p, f->Name + skip, f->NameLen - skip);
                                p += f->NameLen - skip;
                                memcpy(p, "\r\n", 2);
                                p += 2;
                            }
                        }
                        // names are UTF-8 (feature 063, contract C2)
                        CopyTextToClipboardU8Report(HWindow, buff, size); // feature 121: a failure is reported
                        free(buff);
                    }
                    else
                        TRACE_E(LOW_MEMORY);
                }
            }
            else
            {
                // store the list in GlobalSelection
                GlobalSelection.Clear();
                int i;
                for (i = 0; i < totalCount; i++)
                {
                    CFileData* f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                    if (f->Selected)
                    {
                        // feature 454 (FR-032): the own name (see the clipboard above)
                        if (!GlobalSelection.Add(i < Dirs->Count, f->Name + TreeNameSkip(f)))
                            break; // low memory
                    }
                }
                GlobalSelection.Sort();
            }
            IdleRefreshStates = TRUE; // force state variables check on next Idle
        }
        UpdateWindow(MainWindow->HWindow);

        EndStopRefresh(); // the snooper starts again now
    }
}

void CFilesWindow::RestoreGlobalSelection()
{
    CALL_STACK_MESSAGE1("CFilesWindow::RestoreGlobalSelection()");

    BOOL clipboardValid = IsTextOnClipboard();
    BOOL globalValid = GlobalSelection.GetCount() > 0;
    if (clipboardValid || globalValid)
    {
        BeginStopRefresh(); // snooper takes a break

        CLoadSelectionOperation operation = lsoCOPY;
        BOOL clipboard = !globalValid;
        CLoadSelectionDialog dlg(HWindow, &operation, &clipboard, clipboardValid, globalValid);
        if (dlg.Execute() == IDOK)
        {
            CNames* selection = &GlobalSelection;
            CNames clipboardSelection;
            if (clipboard)
            {
                clipboardSelection.LoadFromClipboard(HWindow);
                selection = &clipboardSelection; // sorted below (feature 231)
            }
            // feature 231: names compared as this panel's folder compares them - in a case-sensitive
            // folder "a.txt" does not select "A.txt"
            BOOL caseSensitive = IsCaseSensitive();
            if (IsTreeActive())
            {
                // feature 454 (review 16): in a tree the names are those of the focused row's folder,
                // compared as that folder compares them (a case-sensitive folder below a root that is
                // not) - by the rule the panel uses for its own folder (review 17: one rule for the
                // root's rows and the nested ones)
                CFileData* ff = TreeItemAt(FocusedIndex);
                if (ff != NULL && TreeNameSkip(ff) > 0) // a nested row (never "..")
                {
                    CSalMaxPathBuffer folder;
                    if (folder.Get() == NULL) // the folder's rule is not known: the selection stays
                    {
                        TRACE_E(LOW_MEMORY);
                        UpdateWindow(MainWindow->HWindow);
                        EndStopRefresh();
                        return;
                    }
                    if (TreeItemFolder(ff, folder, folder.Size()))
                    {
                        CReadingServer asking(folder); // feature 559
                        caseSensitive = SalDirIsCaseSensitive(folder);
                    }
                }
            }
            selection->SetCaseSensitive(caseSensitive);
            selection->Sort();

            int count = Files->Count + Dirs->Count;
            int i;
            for (i = 0; i < count; i++)
            {
                BOOL isDir = i < Dirs->Count;
                CFileData* file = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                if (clipboard)
                    isDir = FALSE; // when using the clipboard everything is in Files
                // feature 454 (FR-032): in a tree only the rows of the focused row's folder, by their
                // own names; the rest is deselected (a selection stays in one folder); ".." never
                if (IsTreeActive() && (!TreeInFocusFolder(i) || (i < Dirs->Count && strcmp(file->Name, "..") == 0)))
                {
                    if (file->Selected)
                        SetSel(FALSE, file);
                    continue;
                }
                const char* ownName = file->Name + TreeNameSkip(file);
                switch (operation)
                {
                case lsoCOPY:
                {
                    SetSel(selection->Contains(isDir, ownName), file);
                    break;
                }

                case lsoOR:
                {
                    if (selection->Contains(isDir, ownName))
                        SetSel(TRUE, file);
                    break;
                }

                case lsoDIFF:
                {
                    if (file->Selected)
                        SetSel(!selection->Contains(isDir, ownName), file);
                    break;
                }

                case lsoAND:
                {
                    SetSel(file->Selected && selection->Contains(isDir, ownName), file);
                    break;
                }

                default:
                {
                    TRACE_E("Unknown operation: " << operation);
                    break;
                }
                }
            }
            RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
            PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
        }
        UpdateWindow(MainWindow->HWindow);
        EndStopRefresh(); // the snooper starts again now
    }
}

void CFilesWindow::StoreSelection()
{
    CALL_STACK_MESSAGE1("CFilesWindow::StoreSelection()");
    OldSelection.Clear();
    int count = GetSelCount();
    if (count != 0)
    {
        OldSelection.SetCaseSensitive(IsCaseSensitive() || IsTreeActive()); // feature 454: exact in a tree (review 12)
        int totalCount = Files->Count + Dirs->Count;
        int i;
        for (i = 0; i < totalCount; i++)
        {
            BOOL isDir = i < Dirs->Count;
            CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            if (f->Selected)
            {
                if (!OldSelection.Add(isDir, f->Name))
                    break; // low memory
            }
        }
        OldSelection.Sort();
        IdleRefreshStates = TRUE; // force state variables check on next Idle
    }
}

void CFilesWindow::Reselect()
{
    CALL_STACK_MESSAGE1("CFilesWindow::Reselect()");
    int count = Files->Count + Dirs->Count;
    int i;
    if (IsTreeActive())
        TreeSelectStored(OldSelection, TRUE); // feature 454: twins and case renames (review 13)
    else
    {
        for (i = 0; i < count; i++)
        {
            BOOL isDir = i < Dirs->Count;
            CFileData* file = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            if (OldSelection.Contains(isDir, file->Name))
                SetSel(TRUE, file);
            else
                SetSel(FALSE, file);
        }
    }
    TreeConfineToFirstSelected(); // feature 454 (FR-032, review 12): SetSel(BOOL, CFileData*) does not
    RepaintListBox(DRAWFLAG_DIRTY_ONLY | DRAWFLAG_SKIP_VISTEST);
    PostMessage(HWindow, WM_USER_SELCHANGED, 0, 0);
}

void CFilesWindow::ShowHideNames(int mode)
{
    BOOL refreshPanel = FALSE;
    // feature 454: the hidden names are own names matched while the root is read; a nested tree row
    // is never read there - hiding a selection of a nested folder (by selected or by unselected
    // names) is refused instead of hiding the root's items of the same names
    if ((mode == 1 || mode == 2) && IsTreeActive())
    {
        int totalCount = Files->Count + Dirs->Count;
        for (int i = 0; i < totalCount; i++)
        {
            CFileData* f = (i < Dirs->Count) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            if (f->Selected && TreeNameSkip(f) != 0)
            {
                MessageBeep(MB_ICONEXCLAMATION);
                return;
            }
        }
    }
    switch (mode)
    {
    case 0: // show all
    {
        if (HiddenNames.GetCount() > 0)
        {
            HiddenNames.Clear();
            refreshPanel = TRUE;
        }
        break;
    }

    case 1: // hide selected names
    {
        int count = GetSelCount();
        if (count > 0)
        {
            int totalCount = Files->Count + Dirs->Count;
            int startIndex = 0;
            if (Dirs->Count > 0 && strcmp(Dirs->At(0).Name, "..") == 0) // ".." should not appear in the array
                startIndex = 1;
            int i;
            for (i = 0; i < totalCount; i++)
            {
                BOOL isDir = i < Dirs->Count;
                CFileData* f = isDir ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
                if (f->Selected)
                {
                    if (!HiddenNames.Add(isDir, f->Name))
                        break; // low memory, we will not continue
                    refreshPanel = TRUE;
                }
            }
        }
        break;
    }

    case 2: // hide unselected name
    {
        int totalCount = Files->Count + Dirs->Count;
        int startIndex = 0;
        if (Dirs->Count > 0 && strcmp(Dirs->At(0).Name, "..") == 0) // ".." should not appear in the array
            startIndex = 1;
        int i;
        for (i = startIndex; i < totalCount; i++)
        {
            BOOL isDir = i < Dirs->Count;
            CFileData* f = (isDir) ? &Dirs->At(i) : &Files->At(i - Dirs->Count);
            if (!f->Selected && TreeNameSkip(f) == 0) // feature 454: the root's items only (see above)
            {
                if (!HiddenNames.Add(isDir, f->Name))
                    break; // low memory, we will not continue
                refreshPanel = TRUE;
            }
        }
        break;
    }

    default:
    {
        TRACE_E("ShowHideNames: unknown mode=" << mode);
    }
    }

    if (refreshPanel)
    {
        if (mode == 1 || mode == 2)
            HiddenNames.SetCaseSensitive(IsCaseSensitive());
        HiddenNames.Sort();
        HANDLES(EnterCriticalSection(&TimeCounterSection));
        int t1 = MyTimeCounter++;
        HANDLES(LeaveCriticalSection(&TimeCounterSection));
        PostMessage(HWindow, WM_USER_REFRESH_DIR, 0, t1);
    }
}

void CFilesWindow::SetAutomaticRefresh(BOOL value, BOOL force)
{
    CALL_STACK_MESSAGE_NONE
    if (force || AutomaticRefresh != value)
    {
        AutomaticRefresh = value;
        /* // "throwing away" the refresh mark from the directory line
    // it crashed here; a destroyed object was called
    if (DirectoryLine != NULL)                       
      DirectoryLine->SetAutomatic(AutomaticRefresh);
*/
    }
}

void CFilesWindow::GotoRoot()
{
    CALL_STACK_MESSAGE1("CFilesWindow::GotoRoot()");
    TopIndexMem.Clear(); // long jump

    char root[SAL_ROOT_PATH_SIZE];
    if (Is(ptDisk) || Is(ptZIPArchive))
    {
        if (Is(ptZIPArchive) && GetZIPPath()[0] != 0) // we are not in the root of the archive -> go there
        {
            ChangePathToArchive(GetZIPArchive(), "");
        }
        else // go to the root of the Windows path
        {
            if (IsUNCRootPath(GetPath()) && Plugins.GetFirstNethoodPluginFSName(root))
            {
                ChangePathToPluginFS(root, "");
            }
            else if (Is(ptDisk) && SalUncShareRootServerPath(GetPath(), root, _countof(root)))
            { // feature 284: no Network plugin - the root of a share offers the server's shares,
                // the way Change Directory does with "\\server\" (feature 125); from an archive
                // the way leads to the share's root as before
                ChangeDir(root);
            }
            else
            {
                GetRootPath(root, GetPath(), _countof(root));
                if (root[0] == '\\')
                    root[strlen(root) - 1] = 0; // UNC paths should not end with '\\'
                ChangePathToDisk(HWindow, root);
            }
        }
    }
    else
    {
        if (Is(ptPluginFS))
        {
            CSalMaxPathBuffer fsRoot; // feature 528
            if (fsRoot.Get() != NULL && GetPluginFS()->GetRootPath(fsRoot, fsRoot.Size()))
            {
                char fsname[MAX_PATH];
                strcpy(fsname, GetPluginFS()->GetPluginFSName()); // in case of changes, a local copy of the name
                ChangePathToPluginFS(fsname, fsRoot);
            }
        }
    }
}

void CFilesWindow::GotoHotPath(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::GotoHotPath(%d)", index);
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return;
    //---  switch to a hot path
    CSalMaxPathBuffer path; // feature 524: any path Windows opens (was 2 * MAX_PATH bytes)
    if (path.Get() != NULL && MainWindow->GetExpandedHotPath(HWindow, index, path, path.Size()))
        ChangeDir(path);
}

BOOL CFilesWindow::SetUnescapedHotPath(int index)
{
    CALL_STACK_MESSAGE2("CFilesWindow::SetUnescapedHotPath(%d)", index);
    if (index < 0 || index >= HOT_PATHS_COUNT)
        return FALSE;
    CSalMaxPathBuffer path; // feature 524: the panel's location whole (was 2 * MAX_PATH bytes)
    if (path.Get() == NULL)
        return FALSE;
    if (!GetGeneralPath(path, path.Size(), TRUE) && (int)strlen(path) == path.Size() - 1) // feature 097: a cut path is never stored
    {
        SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
        return FALSE;
    }
    return MainWindow->SetUnescapedHotPath(index, path);
}

BOOL CFilesWindow::SetUnescapedHotPathToEmptyPos()
{
    CALL_STACK_MESSAGE1("CFilesWindow::SetUnescapedHotPathToEmptyPos()");
    int index = MainWindow->GetUnassignedHotPathIndex();
    if (index != -1)
    {
        CSalMaxPathBuffer path; // feature 524: the panel's location whole (was 2 * MAX_PATH bytes)
        if (path.Get() == NULL)
            return FALSE;
        if (!GetGeneralPath(path, path.Size(), TRUE) && (int)strlen(path) == path.Size() - 1) // feature 097: a cut path is never stored
        {
            SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGPATH), LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        return MainWindow->SetUnescapedHotPath(index, path);
    }
    return FALSE;
}

#ifndef _WIN64

BOOL AreNextPathComponents(const char* relPath, const char* nextComp)
{
    int len = (int)strlen(nextComp);
    return StrNICmp(relPath, nextComp, len) == 0 && (relPath[len] == '\\' || relPath[len] == 0);
}

#endif // _WIN64

void CFilesWindow::OpenActiveFolder()
{
    CALL_STACK_MESSAGE1("CFilesWindow::OpenActiveFolder()");
    if (Is(ptDisk) && CheckPath(TRUE) != ERROR_USER_TERMINATED)
    {
        UserWorkedOnThisPath = TRUE;
        const char* path = GetPath();

#ifndef _WIN64
        // replace "C:\\Windows\\sysnative\\*" with "C:\\Windows\\system32\\*" on 64-bit systems
        // the Explorer process knows nothing about "sysnative", so let's not bother users with it,
        // also replace "C:\\Windows\\system32\\*" with "C:\\Windows\\SysWOW64\\*"
        //  (except for a group of directories excluded from the redirector that thus point back to System32)
        char dirName[MAX_PATH];
        dirName[0] = 0;
        if (Windows64Bit && WindowsDirectory[0] != 0)
        {
            BOOL done = FALSE;
            lstrcpyn(dirName, WindowsDirectory, MAX_PATH);
            if (SalPathAppend(dirName, "Sysnative", MAX_PATH))
            {
                int len = (int)strlen(dirName);
                if (StrNICmp(path, dirName, len) == 0 && (path[len] == '\\' || path[len] == 0))
                {
                    lstrcpyn(dirName, WindowsDirectory, MAX_PATH);
                    SalPathAppend(dirName, "System32", MAX_PATH);        // if Sysnative fit, System32 will fit as well
                    if (strlen(dirName) + strlen(path + len) < MAX_PATH) // feature 027: keep dirName bounded; Explorer is MAX_PATH anyway
                    {
                        memmove(dirName + strlen(dirName), path + len, strlen(path + len) + 1);
                        path = dirName;
                    }
                    done = TRUE;
                }
            }
            if (!done)
            {
                lstrcpyn(dirName, WindowsDirectory, MAX_PATH);
                if (SalPathAppend(dirName, "System32", MAX_PATH))
                {
                    int len = (int)strlen(dirName);
                    if (StrNICmp(path, dirName, len) == 0 && (path[len] == '\\' || path[len] == 0))
                    {
                        // check whether it is a directory excluded from the redirector
                        if (path[len] == '\\' &&
                            (AreNextPathComponents(path + len + 1, "catroot") ||
                             AreNextPathComponents(path + len + 1, "catroot2") ||
                             Windows7AndLater && AreNextPathComponents(path + len + 1, "DriverStore") ||
                             AreNextPathComponents(path + len + 1, "drivers\\etc") ||
                             AreNextPathComponents(path + len + 1, "LogFiles") ||
                             AreNextPathComponents(path + len + 1, "spool")))
                        {
                            done = TRUE;
                        }
                        if (!done)
                        {
                            lstrcpyn(dirName, WindowsDirectory, MAX_PATH);
                            SalPathAppend(dirName, "SysWOW64", MAX_PATH);        // if System32 fit, SysWOW64 will fit as well
                            if (strlen(dirName) + strlen(path + len) < MAX_PATH) // feature 027: keep dirName bounded
                            {
                                memmove(dirName + strlen(dirName), path + len, strlen(path + len) + 1);
                                path = dirName;
                            }
                        }
                    }
                }
            }
        }
#endif // _WIN64

        char itemName[SAL_FIND_NAME_U8]; // AlterFileName copies a full name unbounded (feature 027; was MAX_PATH)
        itemName[0] = 0;
        if (FocusedIndex < Dirs->Count + Files->Count)
        {
            CFileData* item = (FocusedIndex < Dirs->Count) ? &Dirs->At(FocusedIndex) : &Files->At(FocusedIndex - Dirs->Count);
            // hack for people who need to focus a Unicode name in Explorer; we try it via the short name
            AlterFileName(itemName, item->DosName != NULL ? item->DosName : item->Name, -1, Configuration.FileNameFormat, 0, FocusedIndex < Dirs->Count);
            if (FocusedIndex < Dirs->Count && FocusedIndex == 0 && strcmp(itemName, "..") == 0)
                itemName[0] = 0;
        }

        OpenFolderAndFocusItem(HWindow, path, itemName);
    }
    else if (Is(ptPluginFS) &&
             GetPluginFS()->NotEmpty() &&
             GetPluginFS()->IsServiceSupported(FS_SERVICE_OPENACTIVEFOLDER))
    {
        UserWorkedOnThisPath = TRUE;
        GetPluginFS()->OpenActiveFolder(GetPluginFS()->GetPluginFSName(), HWindow);
    }
}

BOOL CFilesWindow::CommonRefresh(HWND parent, int suggestedTopIndex, const char* suggestedFocusName,
                                 BOOL refreshListBox, BOOL readDirectory, BOOL isRefresh)
{
    CALL_STACK_MESSAGE6("CFilesWindow::CommonRefresh(, %d, %s, %d, %d, %d)", suggestedTopIndex,
                        suggestedFocusName, refreshListBox, readDirectory, isRefresh);

    //TRACE_I("common refresh: begin");
    if (readDirectory) // if only the top index and focus name should be reflected, this is not needed (could even be harmful, so we do not call it)
    {
        DirectoryLineSetText();
        if (Parent->GetActivePanel() == this)
        {
            Parent->EditWindowSetDirectory();
        }
    }

    //TRACE_I("read directory: begin");
    BOOL ret = FALSE;
    if (!readDirectory || ReadDirectory(parent, isRefresh))
        ret = TRUE;
    else
    {
        if (Is(ptDisk) || Is(ptZIPArchive))
            DetachDirectory(this); // something went wrong
    }
    //TRACE_I("read directory: begin");

    // feature 454 (FR-022): a tree back at a remembered root focuses the row it had there, unless
    // the caller asks for another one (taken in any case: it belongs to this listing only)
    char treeFocus[3 * MAX_PATH + 1]; // a relative name is shorter (SAL_LISTING_NAME_MAX_BYTES)
    if (TreeTakeRestoredFocus(treeFocus, _countof(treeFocus)) && suggestedFocusName == NULL && !isRefresh)
        suggestedFocusName = treeFocus;

    if (refreshListBox)
    {
        // find the item that should be selected
        int suggestedFocusIndex = -1;
        int suggestedFocusIndexIgnCase = -1;
        if (suggestedFocusName != NULL)
        {
            int i;
            for (i = 0; i < Dirs->Count; i++)
            {
                // feature 092: the file system's identity rule, not the code-page byte fold
                if (SalNameEqualOrdinalCI(Dirs->At(i).Name, -1, suggestedFocusName, -1))
                {
                    if (suggestedFocusIndexIgnCase == -1)
                        suggestedFocusIndexIgnCase = i;
                    if (strcmp(Dirs->At(i).Name, suggestedFocusName) == 0)
                    {
                        suggestedFocusIndex = i;
                        break; // found the exact requested name
                    }
                }
            }
            if (suggestedFocusIndex == -1) // search among files as well (e.g., when returning from a ZIP archive)
            {
                for (i = 0; i < Files->Count; i++)
                {
                    if (SalNameEqualOrdinalCI(Files->At(i).Name, -1, suggestedFocusName, -1))
                    {
                        if (suggestedFocusIndexIgnCase == -1)
                            suggestedFocusIndexIgnCase = i + Dirs->Count;
                        if (strcmp(Files->At(i).Name, suggestedFocusName) == 0)
                        {
                            suggestedFocusIndex = i + Dirs->Count;
                            break; // found the exact requested name
                        }
                    }
                }
            }
            // if the exact requested name was not found, use the name matching aside from case (if any)
            if (suggestedFocusIndex == -1)
                suggestedFocusIndex = suggestedFocusIndexIgnCase;
        }

        //TRACE_I("refresh listbox: begin");
        RefreshListBox(0, suggestedTopIndex, suggestedFocusIndex, TRUE, !isRefresh);
        //TRACE_I("refresh listbox: end");
    }

    DirectoryLine->InvalidateIfNeeded();
    //TRACE_I("common refresh: end");
    return ret;
}

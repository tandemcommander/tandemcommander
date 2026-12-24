// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include "undelete.rh"
#include "undelete.rh2"
#include "lang\lang.rh"

#include "miscstr.h"
#include "os.h"
#include "volume.h"
#include "snapshot.h"
#include "dialogs.h"
#include "undelete.h"

#include "library\volenum.h"
#include "splfiledlg.h" // feature 104: Unicode file and folder pickers

// feature 104: the dialogs' path fields as UTF-8. The fields are Unicode windows (comctl32 6),
// but they were filled with SetDlgItemText A (a UTF-8 panel path shown as mojibake) and read with
// GetDlgItemText A (best fit: '?' or a look-alike - another existing image file or target folder).
static void SetDlgItemTextU8(HWND dlg, int id, const char* text)
{
    WCHAR* w = SplU8ToWAlloc(text);
    if (w != NULL)
        SetDlgItemTextW(dlg, id, w);
    else
        SalSetDlgItemTextU8(dlg, id, text != NULL ? text : ""); // not UTF-8: code-page text
    free(w);
}

// FALSE (and an empty 'buf') when the text's UTF-8 form does not fit 'bufSize' bytes
static BOOL GetDlgItemTextU8(HWND dlg, int id, char* buf, int bufSize)
{
    buf[0] = 0;
    HWND ctrl = GetDlgItem(dlg, id);
    int len = ctrl != NULL ? GetWindowTextLengthW(ctrl) + 1 : 1;
    WCHAR* w = (WCHAR*)malloc(len * sizeof(WCHAR));
    if (w == NULL)
        return FALSE;
    w[0] = 0;
    if (ctrl != NULL)
        GetWindowTextW(ctrl, w, len);
    BOOL ret = SplWToU8(w, buf, bufSize) > 0;
    free(w);
    return ret;
}

#pragma comment(lib, "UxTheme.lib")

// ****************************************************************************
//
//  CSnapshotProgressDlg
//

CSnapshotProgressDlg::CSnapshotProgressDlg(HWND parent, CObjectOrigin origin)
    : CDialog(HLanguage, IDD_SNAPSHOTPROGRESSDLG, parent, origin)
{
    ProgressBar = NULL;
    WantCancel = FALSE;
}

void CSnapshotProgressDlg::SetProgressText(int resID)
{
    CALL_STACK_MESSAGE2("CSnapshotProgressDlg::SetProgressText(%d)", resID);
    SalSetDlgItemTextU8(HWindow, IDC_LABEL_FILENAME, String<char>::LoadStr(resID));
}

void CSnapshotProgressDlg::SetProgressText(int resID, int number)
{
    CALL_STACK_MESSAGE3("CSnapshotProgressDlg::SetProgressText(%d, %d)", resID, number);
    char plural[200];
    CQuadWord qwnumber = CQuadWord(number, 0);
    SalamanderGeneral->ExpandPluralString(plural, _countof(plural), String<char>::LoadStr(resID), 1, &qwnumber);
    char text[200];
    _snprintf_s(text, _TRUNCATE, plural, number);
    SalSetDlgItemTextU8(HWindow, IDC_LABEL_FILENAME, text);
}

void CSnapshotProgressDlg::SetProgress(DWORD progress)
{
    CALL_STACK_MESSAGE2("CSnapshotProgressDlg::SetProgress(0x%X)", progress);
    ProgressBar->SetProgress(progress, NULL);
}

BOOL CSnapshotProgressDlg::GetWantCancel()
{
    CALL_STACK_MESSAGE_NONE
    //CALL_STACK_MESSAGE1("CSnapshotProgressDlg::GetWantCancel()");
    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) // we want responsive GUI
    {
        if (!IsWindow(HWindow) || !IsDialogMessage(HWindow, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    return WantCancel;
}

INT_PTR CSnapshotProgressDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CSnapshotProgressDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        ProgressBar = SalamanderGUI->AttachProgressBar(HWindow, IDC_PROGRESSBAR);
        if (ProgressBar == NULL)
        {
            DestroyWindow(HWindow);
            return FALSE;
        }
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
        break; // we want focus from DefDlgProc
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDCANCEL)
        {
            WantCancel = TRUE;
            return TRUE;
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CCopyProgressDlg
//

CCopyProgressDlg::CCopyProgressDlg(HWND parent, CObjectOrigin origin)
    : CDialog(HLanguage, IDD_COPYPROGRESSDLG, parent, origin)
{
    CALL_STACK_MESSAGE1("CCopyProgressDlg::CCopyProgressDlg(, )");
    ProgressBar1 = ProgressBar2 = NULL;
    WantCancel = FALSE;
    FileProgress = TotalProgress = 0;
    SrcName[0] = DestName[0] = 0;
    Changed[0] = Changed[1] = Changed[2] = Changed[3] = 0;
    LastTick = 0;
}

// feature 115: a path that does not fit the label buffer is shown as "..." + its END (the name),
// cut at a whole UTF-8 character - Restore Encrypted Files walks paths of any length, and the
// plain cut kept the beginning and lost the name (and could end inside a character)
static void CopyPathForLabel(char* buf, int bufSize, const char* path)
{
    size_t len = strlen(path);
    if (len < (size_t)bufSize)
    {
        memcpy(buf, path, len + 1);
        return;
    }
    const char* tail = path + len - (bufSize - 4); // "..." + tail + NUL
    while (((unsigned char)*tail & 0xC0) == 0x80)  // not inside a character
        tail++;
    memcpy(buf, "...", 3);
    memcpy(buf + 3, tail, strlen(tail) + 1);
}

void CCopyProgressDlg::SetSourceFileName(const char* fileName)
{
    CALL_STACK_MESSAGE2("CCopyProgressDlg::SetSourceFileName(%s)", fileName);
    CopyPathForLabel(SrcName, _countof(SrcName), fileName); // feature 114: was an unbounded strcpy
    Changed[0] = TRUE;
    UpdateControls();
}

void CCopyProgressDlg::SetDestFileName(const char* fileName)
{
    CALL_STACK_MESSAGE2("CCopyProgressDlg::SetDestFileName(%s)", fileName);
    CopyPathForLabel(DestName, _countof(DestName), fileName); // feature 114: was an unbounded strcpy
    Changed[1] = TRUE;
    UpdateControls();
}

void CCopyProgressDlg::SetFileProgress(DWORD progress)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CCopyProgressDlg::SetFileProgress(0x%X)", progress);
    FileProgress = progress;
    Changed[2] = TRUE;
    UpdateControls();
}

void CCopyProgressDlg::SetTotalProgress(DWORD progress)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CCopyProgressDlg::SetTotalProgress(0x%X)", progress);
    TotalProgress = progress;
    Changed[3] = TRUE;
    UpdateControls();
}

void CCopyProgressDlg::UpdateControls(BOOL now)
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE2("CCopyProgressDlg::UpdateControls(%d)", now);
    DWORD tick = GetTickCount();
    if (now || tick - LastTick >= 50)
    {
        if (Changed[0])
        {
            Label1->SetText(SrcName);
            Changed[0] = FALSE;
        }
        if (Changed[1])
        {
            Label2->SetText(DestName);
            Changed[1] = FALSE;
        }
        if (Changed[2])
        {
            ProgressBar1->SetProgress(FileProgress, NULL);
            Changed[2] = FALSE;
        }
        if (Changed[3])
        {
            ProgressBar2->SetProgress(TotalProgress, NULL);
            Changed[3] = FALSE;
        }
        LastTick = tick;
    }
}

BOOL CCopyProgressDlg::GetWantCancel()
{
    CALL_STACK_MESSAGE_NONE
    //  CALL_STACK_MESSAGE1("CCopyProgressDlg::GetWantCancel()");

    MSG msg;
    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) // we want responsive GUI
    {
        if (!IsWindow(HWindow) || !IsDialogMessage(HWindow, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    UpdateControls();
    return WantCancel;
}

INT_PTR CCopyProgressDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CCopyProgressDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        ProgressBar1 = SalamanderGUI->AttachProgressBar(HWindow, IDC_PROGRESS_FILE);
        ProgressBar2 = SalamanderGUI->AttachProgressBar(HWindow, IDC_PROGRESS_TOTAL);
        Label1 = SalamanderGUI->AttachStaticText(HWindow, IDC_LABEL_SOURCE, STF_PATH_ELLIPSIS);
        Label2 = SalamanderGUI->AttachStaticText(HWindow, IDC_LABEL_DEST, STF_PATH_ELLIPSIS);
        if (ProgressBar1 == NULL || ProgressBar2 == NULL || Label1 == NULL || Label2 == NULL)
        {
            DestroyWindow(HWindow);
            return FALSE;
        }
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
        break; // request focus from DefDlgProc
    }

    case WM_COMMAND:
    {
        if (LOWORD(wParam) == IDCANCEL)
        {
            if (!WantCancel)
            {
                UpdateControls(TRUE);
                if (SalamanderGeneral->SalMessageBox(HWindow, String<char>::LoadStr(IDS_WANTCANCEL),
                                                     String<char>::LoadStr(IDS_QUESTION),
                                                     MB_YESNO | MB_ICONQUESTION) == IDYES)
                {
                    WantCancel = TRUE;
                }
            }
            return TRUE;
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CConnectDialog
//

CConnectDialog::CConnectDialog(HWND parent, int panel)
    : CDialog(HLanguage, IDD_CONNECT, IDD_CONNECT, parent)
{
    if (Volume.Get() != NULL)
        Volume[0] = 0;
    hDrivesImg = NULL;
    Panel = panel;
}

void CConnectDialog::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CConnectDialog::Transfer()");
    ti.CheckBox(IDC_CHECK_SCANVACANT, ConfigScanVacantClusters);
    ti.CheckBox(IDC_CHECK_SHOWEXISTING, ConfigShowExistingFiles);
    ti.CheckBox(IDC_CHECK_SHOWZEROFILES, ConfigShowZeroFiles);
    ti.CheckBox(IDC_CHECK_SHOWEMPTYDIRS, ConfigShowEmptyDirs);
    ti.CheckBox(IDC_CHECK_SHOWMETAFILES, ConfigShowMetafiles);
    ti.CheckBox(IDC_CHECK_ESTIMATEDAMAGE, ConfigEstimateDamage);
}

// feature 114: the volume list as UTF-16. Its texts are UTF-8 (mount folders and labels come from
// the W layer); the A messages showed a mount folder or label outside ASCII as mojibake, and
// LVM_GETITEMA gave the mount folder back through the code page - a best-fit look-alike path was
// then opened. A text that is not UTF-8 (code-page text) is converted from the code page.
static WCHAR* VolumeListTextW(const char* text)
{
    if (text == NULL)
        text = "";
    WCHAR* w = SplU8ToWAlloc(text);
    if (w == NULL)
    {
        int n = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
        w = (WCHAR*)malloc((n > 0 ? n : 1) * sizeof(WCHAR));
        if (w != NULL)
        {
            w[0] = 0;
            if (n > 0)
                MultiByteToWideChar(CP_ACP, 0, text, -1, w, n);
        }
    }
    return w;
}

static void SetVolumeListSubItem(HWND hList, int item, int subItem, const char* text)
{
    WCHAR* w = VolumeListTextW(text);
    LVITEMW itemInfo;
    memset(&itemInfo, 0, sizeof(itemInfo));
    itemInfo.mask = LVIF_TEXT;
    itemInfo.iItem = item;
    itemInfo.iSubItem = subItem;
    itemInfo.pszText = w != NULL ? w : const_cast<WCHAR*>(L"");
    SendMessageW(hList, LVM_SETITEMW, 0, (LPARAM)&itemInfo);
    free(w);
}

void CConnectDialog::AddVolumeDetails(const char* root, const char* volumeName, const char* volumeFS,
                                      const CQuadWord& bytesTotal, const CQuadWord& bytesFree,
                                      const char* volumeGUIDPath, int serial, BOOL selected)
{
    LVITEMW itemInfo;
    memset(&itemInfo, 0, sizeof(itemInfo));
    itemInfo.iItem = serial;

    WCHAR* rootW = VolumeListTextW(root);
    itemInfo.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_STATE;
    itemInfo.iSubItem = 0;
    itemInfo.pszText = rootW != NULL ? rootW : const_cast<WCHAR*>(L"");
    itemInfo.iImage = serial;
    itemInfo.stateMask = LVIS_FOCUSED; // using LVIS_FOCUSED instead of LVIS_SELECTED (we can switch to multi-select ListView)
    if (selected)
        itemInfo.state = LVIS_FOCUSED;
    else
        itemInfo.state = 0;
    int item = (int)SendMessageW(hList, LVM_INSERTITEMW, 0, (LPARAM)&itemInfo);
    free(rootW);

    SetVolumeListSubItem(hList, item, 1, volumeName);
    SetVolumeListSubItem(hList, item, 2, volumeFS);

    char buf[SAL_SHORTTEXT_U8]; // feature 527: the sizes are UTF-8
    SetVolumeListSubItem(hList, item, 3, bytesTotal != CQuadWord(-1, -1) && SalamanderGeneral->PrintDiskSizeU8(buf, _countof(buf), bytesTotal, 0) ? buf : "");
    SetVolumeListSubItem(hList, item, 4, bytesFree != CQuadWord(-1, -1) && SalamanderGeneral->PrintDiskSizeU8(buf, _countof(buf), bytesFree, 0) ? buf : "");

    char buf2[15];
    buf2[0] = 0;
    if (bytesTotal != CQuadWord(-1, -1))
    {
        double pct = (CQuadWord(1000, 0) * bytesFree / bytesTotal).GetDouble() / 10;
        sprintf(buf2, "%5.1f %%", pct);
        SalamanderGeneral->PointToLocalDecimalSeparator(buf2, _countof(buf2));
    }
    SetVolumeListSubItem(hList, item, 5, buf2);
    SetVolumeListSubItem(hList, item, 6, volumeGUIDPath);
}

void CConnectDialog::InitDrives()
{
    CALL_STACK_MESSAGE1("CConnectDialog::InitDrives()");

    // set controls status
    EnableWindow(GetDlgItem(HWindow, IDC_EDIT_IMAGE), FALSE);
    EnableWindow(GetDlgItem(HWindow, IDC_BUTTON_BROWSE), FALSE);
    hList = GetDlgItem(HWindow, IDC_LIST_VOLUMES);
    SendMessage(hList, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_FULLROWSELECT, LVS_EX_FULLROWSELECT);

    // initialize the list view

    // insert columns (column widths will be set at the end using autosize)
    const int columnsCount = 7;
    int headerResId[columnsCount] = {IDS_VOLUME_MOUNT, IDS_VOLUME_NAME, IDS_VOLUME_FORMAT, IDS_VOLUME_SIZE, IDS_VOLUME_FREE, IDS_VOLUME_FREEPROC, IDS_VOLUME_VOLID};
    LVCOLUMN columnInfo;
    columnInfo.mask = LVCF_TEXT | LVCF_FMT;
    int i;
    for (i = 0; i < columnsCount; i++)
    {
        columnInfo.pszText = String<char>::LoadStr(headerResId[i]);
        if (i >= 3 && i <= 5)
            columnInfo.fmt = LVCFMT_RIGHT;
        else
            columnInfo.fmt = LVCFMT_LEFT;
        SalListViewInsertColumnU8(hList, i, &columnInfo);
    }

    // prepare the image list and fill in the list view
    hDrivesImg = ImageList_Create(16, 16, SalamanderGeneral->GetImageListColorFlags() | ILC_MASK, 0, 1);

    // get info about current panel and focused item
    int sourcePanelType;
    CSalMaxPathBuffer sourcePanelPath; // feature 528: any length
    if (sourcePanelPath.Get() == NULL)
        return;
    char* archiveOrFS = NULL;
    sourcePanelPath[0] = 0;
    sourcePanelPath[1] = 0;
    BOOL ret = SalamanderGeneral->GetPanelPath(Panel, sourcePanelPath, sourcePanelPath.Size(), &sourcePanelType, &archiveOrFS);
    if (ret)
    {
        switch (sourcePanelType)
        {
        // DOS/WIN or UNC path
        case PATH_TYPE_WINDOWS:
        {
            // pre-fill the disk image path with focused file
            BOOL isDir;
            const CFileData* data = SalamanderGeneral->GetPanelFocusedItem(Panel, &isDir);
            if (data && !isDir)
            {
                if (SalamanderGeneral->SalPathAppend(sourcePanelPath, data->Name, sourcePanelPath.Size()))
                {
                    SetDlgItemTextU8(HWindow, IDC_EDIT_IMAGE, sourcePanelPath); // feature 104
                }
            }
            break;
        }

        case PATH_TYPE_FS:
        {
            // remove the "del:" prefix so correct path will be selected when opening this dialog box on Undelete path
            if (archiveOrFS != NULL)
                memmove(sourcePanelPath, archiveOrFS + 1, strlen(archiveOrFS + 1) + 1);
            break;
        }

        // can't do much about this
        default:
            break;
        }
    }

    char sourcePanelGUIDPath[MAX_PATH];
    sourcePanelGUIDPath[0] = 0;
    if (!SalamanderGeneral->GetResolvedPathMountPointAndGUID(sourcePanelPath, NULL, sourcePanelGUIDPath))
        sourcePanelGUIDPath[0] = 0;

    SendMessage(hList, LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)hDrivesImg);

    VolumeListing<char> volumeListing;
    DWORD err = GetVolumeListing(volumeListing);
    if (err != 0)
    {
        char buf[1024];
        buf[0] = 0;
        lstrcpyn(buf, String<char>::LoadStr(IDS_VOLENUMERATE), sizeof(buf) - 1); // feature 131: bounded, room for the " " below
        if (err != ERROR_SUCCESS)
        {
            strcat(buf, " ");
            int l = (int)strlen(buf);
            SalSystemErrorTextU8(err, buf + l, 1024 - l);
        }
        SalamanderGeneral->SalMessageBox(HWindow, buf, String<char>::LoadStr(IDS_UNDELETE), MSGBOXEX_OK);
    }
    else
    {
        int serial = 0;
        for (i = 0; i < volumeListing.Count; ++i)
        {
            // for simple disks get the icon from system, for mount points or unmounted disks get just plain HDD icon
            // (passing MountPoints instead of volumeName is much faster for some disks)
            HICON icn;
            if (volumeListing[i].MountPoint && (3 == strlen(volumeListing[i].MountPoint)))
                icn = OS<char>::OS_GetDriveIcon(volumeListing[i].MountPoint, volumeListing[i].Type, TRUE, FALSE);
            else
                icn = OS<char>::OS_GetDriveIcon("", DRIVE_FIXED, TRUE, FALSE);

            ImageList_AddIcon(hDrivesImg, icn);
            DestroyIcon(icn);

            // add volume details to the list view
            BOOL selected = FALSE;
            if (sourcePanelGUIDPath[0] != 0)
            {
                selected = (strcmp(volumeListing[i].GUIDPath, sourcePanelGUIDPath) == 0);
            }
            else
            {
                if (volumeListing[i].MountPoint && volumeListing[i].MountPoint[0] != 0 &&
                    SalamanderGeneral->PathIsPrefix(volumeListing[i].MountPoint, sourcePanelPath))
                {
                    selected = true;
                }
            }

            // strip trailing slash from mount points
            if (volumeListing[i].MountPoint && strlen(volumeListing[i].MountPoint) > 3)
                SalamanderGeneral->SalPathRemoveBackslash(volumeListing[i].MountPoint);

            AddVolumeDetails(volumeListing[i].MountPoint, volumeListing[i].VolumeName, volumeListing[i].FSName,
                             volumeListing[i].BytesTotal, volumeListing[i].BytesFree, volumeListing[i].GUIDPath,
                             serial, selected);

            serial++;
        }
    }

    // we have columns header and content, we can (auto)adjust columns width
    for (i = 0; i < columnsCount; i++)
        ListView_SetColumnWidth(hList, i, LVSCW_AUTOSIZE_USEHEADER);

    // select item and ensure it is visible
    int selectIndex = ListView_GetNextItem(hList, -1, LVIS_FOCUSED);
    if (selectIndex == -1)
        selectIndex = 0;
    ListView_SetItemState(hList, selectIndex, LVIS_FOCUSED | LVIS_SELECTED, LVIS_FOCUSED | LVIS_SELECTED);
    ListView_EnsureVisible(hList, selectIndex, FALSE);
}

BOOL CConnectDialog::OnDialogOK()
{
    CALL_STACK_MESSAGE1("CConnectDialog::OnDialogOK()");

    // check if dealing with volume or image
    if (BST_CHECKED == SendMessage(GetDlgItem(HWindow, IDC_CHECK_IMAGE), BM_GETCHECK, 0, 0))
    {
        // disk image
        CSalMaxPathBuffer image; // feature 528: any length
        if (image.Get() == NULL)
            return String<char>::Error(IDS_UNDELETE, IDS_LOWMEM);
        if (!GetDlgItemTextU8(HWindow, IDC_EDIT_IMAGE, image, image.Size())) // feature 104: refused, Volume kept
        {
            SplShowNameTooLong(HWindow, String<char>::LoadStr(IDS_UNDELETE));
            SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(HWindow, IDC_EDIT_IMAGE), TRUE);
            return FALSE;
        }
        strcpy(Volume, image); // the same size

        // reset the volume if the image file does not exist
        DWORD attr = SalamanderGeneral->SalGetFileAttributes(Volume);
        if (attr == INVALID_FILE_ATTRIBUTES ||
            attr & FILE_ATTRIBUTE_DIRECTORY)
        {
            SalamanderGeneral->SalMessageBox(HWindow, String<char>::LoadStr(IDS_IMAGENOTFOUND),
                                             String<char>::LoadStr(IDS_UNDELETE), MSGBOXEX_ICONEXCLAMATION | MSGBOXEX_OK);
            return FALSE;
        }
    }
    else
    {
        // physical disk (feature 114: read as UTF-16 and converted; a mount folder whose UTF-8
        // form does not fit 'Volume' is replaced by the volume's GUID path, never cut)
        HWND hList2 = GetDlgItem(HWindow, IDC_LIST_VOLUMES);
        LVITEMW item;
        memset(&item, 0, sizeof(item));
        WCHAR textW[MAX_PATH];
        item.iItem = (int)SendMessageW(hList2, LVM_GETNEXTITEM, -1, LVNI_ALL | LVNI_SELECTED);
        // get the unique volume name
        textW[0] = 0;
        item.iSubItem = 0;
        item.mask = LVIF_TEXT;
        item.pszText = textW;
        item.cchTextMax = MAX_PATH;
        SendMessageW(hList2, LVM_GETITEMW, 0, (LPARAM)&item);
        Volume[0] = 0;
        if (textW[0] == 0 || SplWToU8(textW, Volume, MAX_PATH) <= 0)
        {
            // get GUID Path
            textW[0] = 0;
            item.iSubItem = 6;
            item.pszText = textW;
            item.cchTextMax = MAX_PATH;
            SendMessageW(hList2, LVM_GETITEMW, 0, (LPARAM)&item);
            if (SplWToU8(textW, Volume, MAX_PATH) <= 0)
                Volume[0] = 0;
        }

        // append current path, if current drive is selected
        int sourcePanelType;
        CSalMaxPathBuffer sourcePanelPath; // feature 528: any length
        BOOL ret = sourcePanelPath.Get() != NULL &&
                   SalamanderGeneral->GetPanelPath(Panel, sourcePanelPath, sourcePanelPath.Size(), &sourcePanelType, NULL);
        if (ret && sourcePanelType == PATH_TYPE_WINDOWS)
        {
            // if mount points are supported, check if we are on the correct volume
            // feature 114: both on the W layer - the A function read the UTF-8 paths in the code
            // page, so a panel inside a mount folder named outside ASCII and the volume chosen
            // could both "resolve" to the parent volume, and the panel path - on another volume -
            // replaced the volume chosen
            char vol1[MAX_PATH], vol2[MAX_PATH];
            if (UndGetVolumePathNameU8(sourcePanelPath, vol1, MAX_PATH) &&
                UndGetVolumePathNameU8(Volume, vol2, MAX_PATH) &&
                !strcmp(vol1, vol2))
                strcpy(Volume, sourcePanelPath);
        }
    }
    return TRUE;
}

void CConnectDialog::OnImageBrowse()
{
    // feature 104: the field and the open dialog as UTF-8 / UTF-16 (SplGetFileNameU8) - the
    // code-page dialog gave a name outside the code page as '?' or as a look-alike existing image
    GetDlgItemTextU8(HWindow, IDC_EDIT_IMAGE, Volume, MAX_PATH); // empty when it does not fit

    OPENFILENAME openInfo;
    memset(&openInfo, 0, sizeof(OPENFILENAME));
    openInfo.lStructSize = sizeof(OPENFILENAME);
    openInfo.hwndOwner = HWindow;
    // feature 549: the names of the two filters come from the language file
    char filter[600];
    _snprintf_s(filter, _TRUNCATE, "%s (*.img;*.ima)|*.IMG;*.IMA|%s (*.*)|*.*|", String<char>::LoadStr(IDS_FILTER_IMAGES),
                String<char>::LoadStr(IDS_FILTER_ALLFILES));
    for (char* p = filter; *p != 0; p++)
        if (*p == '|')
            *p = 0;
    openInfo.lpstrFilter = filter;
    openInfo.lpstrFile = Volume;
    // TODO: this still feels wrong; when the volume is e.g. C:\Work\Altap\, the initial dir becomes garbage because of lpstrFile
    openInfo.lpstrInitialDir = Volume;
    openInfo.nMaxFile = MAX_PATH;
    openInfo.Flags = OFN_FILEMUSTEXIST | OFN_READONLY;
    // SplGetFileNameU8 retries like before when Windows refuses the initial path (e.g. C:\)
    BOOL ret = SplGetFileNameU8(&openInfo, FALSE);
    if (ret)
        SetDlgItemTextU8(HWindow, IDC_EDIT_IMAGE, Volume);
}

INT_PTR CConnectDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CConnectDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
        // feature 512 (F-30): the core themed the dialog before this WM_INITDIALOG (the list got
        // DarkMode_Explorer in Dark); the light "explorer" style set here replaced it - the light
        // horizontal scrollbar. Dark keeps the dark variant of the same style; Default unchanged
        if (IsAppThemed())
            SetWindowTheme(GetDlgItem(HWindow, IDC_LIST_VOLUMES),
                           SalamanderGeneral->IsDarkThemeActive() ? L"DarkMode_Explorer" : L"explorer", NULL);
        InitDrives();
        break;
    }

    case WM_DESTROY:
    {
        // if (hDrivesImg) ImageList_Destroy(hDrivesImg);  // image-list will be released by listview
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDCANCEL:
            EndDialog(HWindow, FALSE);
            return TRUE;

        case IDOK:
            if (!OnDialogOK())
                return TRUE;
            break;

        case IDC_CHECK_IMAGE:
        {
            BOOL checked = (SendDlgItemMessage(HWindow, IDC_CHECK_IMAGE, BM_GETCHECK, 0, 0) == BST_CHECKED);
            EnableWindow(GetDlgItem(HWindow, IDC_LIST_VOLUMES), !checked);
            EnableWindow(GetDlgItem(HWindow, IDC_EDIT_IMAGE), checked);
            EnableWindow(GetDlgItem(HWindow, IDC_BUTTON_BROWSE), checked);
            return TRUE;
        }

        case IDC_BUTTON_BROWSE:
            OnImageBrowse();
            return TRUE;
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CFileNameDialog
//

CFileNameDialog::CFileNameDialog(HWND parent, char* filename)
    : CDialog(HLanguage, IDD_FILENAME, parent)
{
    FileName = filename;
    AllPressed = FALSE;
}

void CFileNameDialog::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CFileNameDialog::Transfer()");
    ti.EditLine(IDC_EDIT_FILENAME, FileName, MAX_PATH, FALSE);
}

INT_PTR CFileNameDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CFileNameDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
        TransferData(ttDataToWindow);
        SetFocus(GetDlgItem(HWindow, IDC_EDIT_FILENAME));
        SendDlgItemMessage(HWindow, IDC_EDIT_FILENAME, EM_SETSEL, 0, 1);
        AllPressed = FALSE;
        return FALSE;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDCANCEL:
            EndDialog(HWindow, FALSE);
            return TRUE;

        case IDC_BUTTON_ALL:
            AllPressed = TRUE;
            return CDialog::DialogProc(uMsg, IDOK, 0);
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CConfigDialog
//

CConfigDialog::CConfigDialog(HWND parent)
    : CDialog(HLanguage, IDD_CONFIG, IDD_CONFIG, parent)
{
}

void CConfigDialog::Transfer(CTransferInfo& ti)
{
    CALL_STACK_MESSAGE1("CConfigDialog::Transfer()");
    ti.EditLine(IDC_EDIT_TEMPPATH, ConfigTempPath, MAX_PATH, FALSE);
    ti.CheckBox(IDC_CHECK_ALWAYSREUSE, ConfigAlwaysReuseScanInfo);
    ti.CheckBox(IDC_CHECK_SAMEPARTITION, ConfigDontShowSamePartitionWarning);
    ti.CheckBox(IDC_CHECK_EFS, ConfigDontShowEncryptedWarning);
}

INT_PTR CConfigDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CConfigDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_BUTTON_BROWSE:
        {
            // feature 104: the Unicode folder picker and the field as UTF-8 (GetTargetDirectory
            // of the plug-in interface returns the code page with best fit, see fs2.cpp)
            char path[MAX_PATH];
            GetDlgItemTextU8(HWindow, IDC_EDIT_TEMPPATH, path, MAX_PATH);
            if (SplBrowseForFolderU8(HWindow, HWindow, String<char>::LoadStr(IDS_UNDELETE),
                                     String<char>::LoadStr(IDS_CHOOSETEMPDIR),
                                     path, MAX_PATH, FALSE, path))
                SetDlgItemTextU8(HWindow, IDC_EDIT_TEMPPATH, path);
            return TRUE;
        }
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CRestoreDialog
//

CRestoreDialog::CRestoreDialog(HWND parent)
    : CDialog(HLanguage, IDD_RESTORE, IDD_RESTORE, parent)
{
}

INT_PTR CRestoreDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CRestoreDialog::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    char path[MAX_PATH + 300];
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        if (Parent != NULL)
            SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);

        if (!SalamanderGeneral->GetPanelPath(PANEL_TARGET, path, MAX_PATH, NULL, NULL))
            path[0] = 0; // feature 528 (on the way): a longer path is not proposed (the buffer was shown as it was)
        SetDlgItemTextU8(HWindow, IDC_EDIT_TARGET, path); // feature 104: a UTF-8 panel path

        int files, dirs;
        char text1[200], text2[MAX_PATH + 100];
        SalamanderGeneral->GetPanelSelection(PANEL_SOURCE, &files, &dirs);
        SalamanderGeneral->GetCommonFSOperSourceDescr(text2, MAX_PATH + 100, PANEL_SOURCE, files, dirs, NULL, FALSE, FALSE);
        // feature 134: the subject is UTF-8 as a whole now (it was a code-page word around a
        // UTF-8 name); the label's own text is read wide so that the sentence is UTF-8 too
        {
            // feature 465: terminated at a whole letter (the A fallback for a label whose UTF-8
            // form did not fit left 'text1' unterminated under the UTF-8 code page)
            SplGetWindowTextU8(GetDlgItem(HWindow, IDC_LABEL_SOURCE), text1, 200);
        }
        BOOL labelSet = FALSE;
        // if it is "file \"name.txt\"" or "directory \"name\"" we find the name and the remaining text
        // we add the strings to text1 so that CSalamanderGUI::SetSubjectTruncatedText can be used
        if (files + dirs <= 1)
        {
            char* beg = strchr(text2, '"');
            char* end = strrchr(text2, '"');
            if (beg == NULL && (beg = strstr(text2, "\xC2\xAB")) != NULL) // feature 549: Ukrainian puts the name into angle quotation marks
            {
                beg++; // the last byte of the mark, as with the one byte of '"'
                for (char* s = beg; (s = strstr(s, "\xC2\xBB")) != NULL; s++)
                    end = s;
            }
            if (beg != NULL && end != NULL && beg < end && end - (beg + 1) < MAX_PATH)
            {
                char fileName[MAX_PATH];
                lstrcpyn(fileName, beg + 1, (int)(end - (beg + 1) + 1));
                memmove(beg + 1 + 2, end, strlen(end) + 1);
                memcpy(beg + 1, "%s", 2);
                _snprintf_s(path, _TRUNCATE, text1, text2);

                BOOL isDir = dirs == 1;
                if (files + dirs == 0)
                    SalamanderGeneral->GetPanelFocusedItem(PANEL_SOURCE, &isDir);
                SalamanderGUI->SetSubjectTruncatedText(GetDlgItem(HWindow, IDC_LABEL_SOURCE), path,
                                                       fileName, isDir, TRUE);
                labelSet = TRUE;
            }
        }
        if (!labelSet)
        {
            _snprintf_s(path, _TRUNCATE, text1, text2);
            SetDlgItemTextU8(HWindow, IDC_LABEL_SOURCE, path);
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_BUTTON_BROWSE:
        {
            // feature 104: the Unicode folder picker and the field as UTF-8 - GetTargetDirectory
            // (plug-in interface) returns the code page with best fit and GetDlgItemText A read
            // the field the same way: the files were restored into a look-alike existing folder
            char title[100];
            char start[MAX_PATH];
            GetDlgItemTextU8(HWindow, IDC_EDIT_TARGET, start, MAX_PATH);
            SplGetWindowTextU8(HWindow, title, 100); // feature 465: terminated; the picker takes UTF-8
            if (SplBrowseForFolderU8(HWindow, HWindow, title, String<char>::LoadStr(IDS_CHOOSETARGET),
                                     path, MAX_PATH, FALSE, start))
                SetDlgItemTextU8(HWindow, IDC_EDIT_TARGET, path);
            return TRUE;
        }

        case IDOK:
        {
            // feature 104: read as UTF-8; a path that does not fit is refused, never cut
            char target[MAX_PATH];
            if (!GetDlgItemTextU8(HWindow, IDC_EDIT_TARGET, target, MAX_PATH))
            {
                SplShowNameTooLong(HWindow, NULL);
                SendMessage(HWindow, WM_NEXTDLGCTL, (WPARAM)GetDlgItem(HWindow, IDC_EDIT_TARGET), TRUE);
                return TRUE; // TargetPath kept, the dialog stays
            }
            lstrcpyn(TargetPath, target, MAX_PATH);
            break;
        }
        }
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
//  CRestoreProgressDlg
//

INT_PTR CRestoreProgressDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CRestoreProgressDlg::DialogProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    if (uMsg == WM_INITDIALOG)
    {
        SalSetDlgItemTextU8(HWindow, IDC_LABEL_UNDELETING, String<char>::LoadStr(IDS_RESTORING));
        SalSetWindowTextU8(HWindow, String<char>::LoadStr(IDS_RESTORE));
        /*HWND hLabel = GetDlgItem(HWindow, IDC_LABEL_UNDELETING);
    SetWindowLong(hLabel, GWL_STYLE, GetWindowLong(hLabel, GWL_STYLE) | SS_RIGHT);*/
    }
    return CCopyProgressDlg::DialogProc(uMsg, wParam, lParam);
}

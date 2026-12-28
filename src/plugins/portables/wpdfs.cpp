// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Windows Portable Devices Plugin for Open Salamander
	
	Copyright (c) 2015 Milan Kase <manison@manison.cz>
	Copyright (c) 2015 Open Salamander Authors
	
	wpdfs.cpp
	Salamander file system.
*/

#include "precomp.h"
#include "fxfs.h"
#include "wpdfs.h"
#include "wpdfsdevicelevel.h"
#include "wpdfscontentlevel.h"
#include "device.h"
#include "config.h"
#include "wpdops.h" // feature 433
#include "wpdview.h" // feature 562
#include "lang/lang.rh"
#include "../../common/salwpdrules.h" // feature 433

////////////////////////////////////////////////////////////////////////////////
// CWpdFS

extern CWpdDeviceList g_oDeviceList;

PCSTR CWpdFS::SUGGESTED_NAME = SuggestedFSName;

CWpdFS::CWpdFS(CFxPluginInterfaceForFS& owner)
    : TFxPluginFSInterface(owner)
{
}

HRESULT WINAPI CWpdFS::GetChildEnumerator(
    _Out_ CFxItemEnumerator*& enumerator,
    CFxItem* parentItem,
    int level,
    PCTSTR wantedChild,
    bool forceRefresh)
{
    HRESULT hr;

    if (level == 0)
    {
        if (forceRefresh)
        {
            g_oDeviceList.SetForceUpdate();
        }

        auto* deviceEnumerator = new CWpdDeviceEnumerator();
        hr = deviceEnumerator->Initialize();
        if (SUCCEEDED(hr))
        {
            enumerator = deviceEnumerator;
        }
        else
        {
            deviceEnumerator->Release();
        }
    }
    else
    {
        CWpdDevice* device;
        CWpdBaseContentItem* parentContent = nullptr;

        if (static_cast<CWpdItem*>(parentItem)->IsDevice())
        {
            device = static_cast<CWpdDeviceItem*>(parentItem)->GetDeviceNoAddRef();
        }
        else
        {
            parentContent = static_cast<CWpdBaseContentItem*>(parentItem);
            device = parentContent->GetDeviceNoAddRef();
        }

        CWpdBaseContentEnumerator* contentEnumerator;
        if (level == 1)
        {
            contentEnumerator = new CWpdStorageEnumerator();
        }
        else
        {
            contentEnumerator = new CWpdContentEnumerator();
        }

        hr = contentEnumerator->Initialize(device, parentContent, wantedChild);
        if (SUCCEEDED(hr))
        {
            enumerator = contentEnumerator;
        }
        else
        {
            contentEnumerator->Release();
        }
    }

    return hr;
}

HRESULT WINAPI CWpdFS::GetEnumeratorForPath(
    _Out_ CFxItemEnumerator*& enumerator,
    _Inout_ CFxPath& path,
    _Out_ int& pathCutIndex,
    _Out_ FILETIME& parentItemTime,
    bool forceRefresh)
{
    CWpdWait wait(WpdFormat(IDS_WAITREADING, FxPathForMessage(std::string(GetAssignedName()).append(":").append(path.GetString()).c_str()).GetString()));
    return __super::GetEnumeratorForPath(enumerator, path, pathCutIndex, parentItemTime, forceRefresh);
}

void WINAPI CWpdFS::GetErrorText(HRESULT hr, CFxString& text) const
{
    if (hr == WPD_E_NOANSWER || hr == WPD_E_RECONNECTED)
    {
        text = WpdErrorTextU8(hr).c_str();
    }
    else
    {
        __super::GetErrorText(hr, text);
    }
}

CFxPluginDataInterface* WINAPI CWpdFS::CreatePluginData(CFxItemEnumerator* enumerator)
{
    // Redirect the call to the enumerator, since the enumerator knows what
    // data it needs.
    auto wpdEnum = static_cast<CWpdEnumerator*>(enumerator);
    return wpdEnum->CreatePluginData(*this);
}

////////////////////////////////////////////////////////////////////////////////
// feature 433: the file operations (wpdops.cpp does the work)

static bool IsWindowsPathU8(const char* p)
{
    return p != nullptr && ((p[0] != 0 && p[1] == ':') || (p[0] == '\\' && p[1] == '\\'));
}

std::string WINAPI CWpdFS::DisplayDir() const
{
    std::string d = GetAssignedName();
    d += ":";
    d += HasCurrentPath() ? GetCurrentPath().GetString() : "\\";
    return d;
}

bool WINAPI CWpdFS::IsFolderForFiles(HWND parent, std::vector<std::string>& comps)
{
    if (!HasCurrentPath() || SalWpdParseTarget(DisplayDir().c_str(), GetAssignedName(), comps) != swtpOk || comps.size() < 2)
    {
        WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
        return false;
    }
    return true;
}

// S_FALSE = there is no such folder: 'notFoundText'
static bool FolderResolved(HWND parent, HRESULT hr, const std::string& notFoundText)
{
    if (hr == S_FALSE)
        WpdMessage(parent, notFoundText);
    else if (FAILED(hr) && hr != FX_E_CANCELLED)
        WpdMessage(parent, WpdFormat(IDS_ERRDEVICEOPEN, WpdErrorTextU8(hr)));
    return hr == S_OK;
}

bool WINAPI CWpdFS::ResolveCurrentFolder(HWND parent, CWpdDevice** device, std::wstring& folderId, ULONG& epoch)
{
    *device = nullptr;
    std::vector<std::string> comps;
    return IsFolderForFiles(parent, comps) &&
           FolderResolved(parent, WpdResolveFolder(comps, device, folderId, epoch), WpdText(IDS_ERRNOTCONTENT));
}

BOOL WINAPI CWpdFS::CopyOrMoveFromFS(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                     int selectedFiles, int selectedDirs, char* targetPath,
                                     BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
{
    return CopyOrMoveFromFSEx(copy, mode, fsName, parent, panel, selectedFiles, selectedDirs, targetPath,
                              2 * MAX_PATH, operationMask, cancelOrHandlePath, dropTarget);
}

BOOL WINAPI CWpdFS::CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs, char* targetPath, int targetPathSize,
                                       BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
{
    UNREFERENCED_PARAMETER(targetPathSize); // 'targetPath' is only read and emptied (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    UNREFERENCED_PARAMETER(dropTarget);
    operationMask = FALSE; // a target is a folder; no rename masks
    cancelOrHandlePath = FALSE;
    if (mode == 1) // the standard dialog with the core's proposal (the other panel's disk path)
    {
        std::vector<CWpdSelItem> items; // a device or a storage is refused before the dialog
        if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
        {
            cancelOrHandlePath = TRUE;
            return TRUE;
        }
        if (targetPath[0] != 0)
            SalamanderGeneral->SetUserWorkedOnPanelPath(PANEL_TARGET);
        return FALSE;
    }
    if (mode == 2) // the core parses the typed path (a disk path; a missing folder is offered to be created)
    {
        cancelOrHandlePath = TRUE;
        return FALSE;
    }
    if (mode == 4) // the path was wrong (already said): the dialog again
        return FALSE;
    // mode 3 ("dir\0mask\0", no mask allowed) or 5 (a drop)
    if (!IsWindowsPathU8(targetPath))
    {
        WpdMessage(parent, WpdText(IDS_ERRONLYDISK));
        cancelOrHandlePath = TRUE;
        return TRUE;
    }
    std::vector<CWpdSelItem> items;
    if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
    {
        cancelOrHandlePath = TRUE;
        return TRUE;
    }
    std::string dir = targetPath; // the first of the two strings
    bool ok = WpdDownload(parent, items, DisplayDir(), dir.c_str(), !copy);
    SalamanderGeneral->PostChangeOnPathNotification(dir.c_str(), TRUE);
    if (!copy)
        SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    targetPath[0] = 0; // the focus stays
    cancelOrHandlePath = ok ? FALSE : TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::CopyOrMoveFromDiskToFS(BOOL copy, int mode, const char* fsName, HWND parent,
                                           const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                           int sourceFiles, int sourceDirs, char* targetPath,
                                           BOOL* invalidPathOrCancel)
{
    return CopyOrMoveFromDiskToFSEx(copy, mode, fsName, parent, sourcePath, next, nextParam, sourceFiles,
                                    sourceDirs, targetPath, 2 * MAX_PATH, invalidPathOrCancel);
}

BOOL WINAPI CWpdFS::CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent,
                                             const char* sourcePath, SalEnumSelection2 next, void* nextParam,
                                             int sourceFiles, int sourceDirs, char* targetPath, int targetPathSize,
                                             BOOL* invalidPathOrCancel)
{
    UNREFERENCED_PARAMETER(sourceFiles);
    UNREFERENCED_PARAMETER(sourceDirs);
    if (invalidPathOrCancel != nullptr)
        *invalidPathOrCancel = FALSE;
    if (mode == 1) // the target proposed in the Copy dialog: this panel's path
    {
        if (!HasCurrentPath())
            return FALSE;
        std::string p = std::string(fsName) + ":" + GetCurrentPath().GetString();
        if (p.size() >= (size_t)targetPathSize) // never offered cut
        {
            targetPath[0] = 0;
            return FALSE;
        }
        memcpy(targetPath, p.c_str(), p.size() + 1);
        return TRUE;
    }
    std::vector<std::string> comps;
    switch (SalWpdParseTarget(targetPath, GetAssignedName(), comps))
    {
    case swtpNotOurs:
        return FALSE; // another file system takes it
    case swtpBadMask:
        WpdMessage(parent, WpdFormat(IDS_ERRTARGETMASK, FxPathForMessage(targetPath).GetString()));
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    case swtpBadPath:
        WpdMessage(parent, WpdFormat(IDS_ERRTARGET, FxPathForMessage(targetPath).GetString()));
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    default:
        break;
    }
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    ULONG epoch;
    if (!FolderResolved(parent, WpdResolveFolder(comps, &device, folderId, epoch),
                        WpdFormat(IDS_ERRTARGET, FxPathForMessage(targetPath).GetString())))
    {
        if (invalidPathOrCancel != nullptr)
            *invalidPathOrCancel = TRUE;
        return FALSE;
    }
    std::string disp = std::string(GetAssignedName()) + ":";
    for (const std::string& c : comps)
        disp += "\\" + c;
    bool ok = WpdUpload(parent, device, folderId, epoch, disp, sourcePath, next, nextParam, !copy);
    device->Release();
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    if (!copy)
        SalamanderGeneral->PostChangeOnPathNotification(sourcePath, TRUE);
    if (!ok && invalidPathOrCancel != nullptr)
        *invalidPathOrCancel = TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::Delete(const char* fsName, int mode, HWND parent, int panel, int selectedFiles,
                           int selectedDirs, BOOL& cancelOrError)
{
    UNREFERENCED_PARAMETER(fsName);
    cancelOrError = FALSE;
    std::vector<CWpdSelItem> items; // a device or a storage is refused before the core's question
    if (!WpdCollectPanelItems(parent, panel, selectedFiles, selectedDirs, items))
    {
        cancelOrError = TRUE;
        return TRUE;
    }
    if (mode == 1)
        return FALSE; // the core's standard question
    bool ok = WpdDelete(parent, items, DisplayDir());
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    cancelOrError = ok ? FALSE : TRUE;
    return TRUE;
}

BOOL WINAPI CWpdFS::CreateDir(const char* fsName, int mode, HWND parent, char* newName, BOOL& cancel)
{
    return CreateDirEx(fsName, mode, parent, newName, 2 * MAX_PATH, cancel);
}

BOOL WINAPI CWpdFS::CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize, BOOL& cancel)
{
    UNREFERENCED_PARAMETER(newNameSize); // 'newName' is only read (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    cancel = FALSE;
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    ULONG epoch;
    if (mode == 1)
    {
        std::vector<std::string> comps;
        cancel = !IsFolderForFiles(parent, comps); // the device list or a device: refused before the dialog
        return FALSE;                              // the standard dialog
    }
    if (!ResolveCurrentFolder(parent, &device, folderId, epoch))
    {
        cancel = TRUE;
        return FALSE;
    }
    bool unknown;
    bool ok = WpdCreateFolder(parent, device, folderId, epoch, newName, DisplayDir(), unknown);
    device->Release();
    if (unknown)
        SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    if (!ok)
        return FALSE; // the dialog again with the name
    SalamanderGeneral->PostRefreshPanelFS(this, TRUE);
    return TRUE; // 'newName' is the plain name: it gets the focus
}

BOOL WINAPI CWpdFS::QuickRename(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                char* newName, BOOL& cancel)
{
    return QuickRenameEx(fsName, mode, parent, file, isDir, newName, MAX_PATH, cancel);
}

BOOL WINAPI CWpdFS::QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                  char* newName, int newNameSize, BOOL& cancel)
{
    UNREFERENCED_PARAMETER(newNameSize); // 'newName' is only read (feature 528)
    UNREFERENCED_PARAMETER(fsName);
    UNREFERENCED_PARAMETER(isDir);
    cancel = FALSE;
    auto* item = reinterpret_cast<CFxItem*>(file.PluginData);
    if (item == nullptr || !static_cast<CWpdItem*>(item)->IsContent()) // refused before the dialog
    {
        WpdMessage(parent, WpdText(IDS_ERRNOTCONTENT));
        cancel = TRUE;
        return FALSE;
    }
    if (mode == 1)
        return FALSE; // the standard dialog
    auto* c = static_cast<CWpdBaseContentItem*>(static_cast<CWpdItem*>(item));
    CWpdDevice* device = nullptr;
    std::wstring folderId;
    ULONG epoch;
    if (!ResolveCurrentFolder(parent, &device, folderId, epoch))
    {
        cancel = TRUE;
        return FALSE;
    }
    CWpdSelItem sel;
    sel.Device = c->GetDeviceNoAddRef();
    sel.Info = c->GetInfo();
    sel.Epoch = c->GetEpoch();
    sel.NameU8 = file.Name;
    bool unknown;
    bool ok = WpdRename(parent, folderId, epoch, sel, newName, DisplayDir(), unknown);
    device->Release();
    if (unknown)
        SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    if (!ok)
        return FALSE;
    SalamanderGeneral->PostRefreshPanelFS(this, FALSE);
    return TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// feature 562: F3 and Enter on a file (wpdview.cpp does the work)

static bool GetFileItem(CFxItem* item, CWpdSelItem& sel)
{
    if (item == nullptr || !static_cast<CWpdItem*>(item)->IsContent() || (item->GetAttributes() & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return false;
    auto* c = static_cast<CWpdBaseContentItem*>(static_cast<CWpdItem*>(item));
    CFxString name;
    c->GetName(name);
    sel.Device = c->GetDeviceNoAddRef();
    sel.Info = c->GetInfo();
    sel.Epoch = c->GetEpoch();
    sel.NameU8 = name.GetString();
    return true;
}

void WINAPI CWpdFS::ViewFile(const char* fsName, HWND parent, CSalamanderForViewFileOnFSAbstract* salamander, CFileData& file)
{
    UNREFERENCED_PARAMETER(fsName);
    CWpdSelItem sel;
    if (GetFileItem(reinterpret_cast<CFxItem*>(file.PluginData), sel))
        WpdViewFile(parent, salamander, sel, DisplayDir());
}

void WINAPI CWpdFS::ExecuteItem(CFxItem& item)
{
    CWpdSelItem sel;
    if (!GetFileItem(&item, sel))
    {
        __super::ExecuteItem(item);
        return;
    }
    int panel;
    if (SalamanderGeneral->GetPanelWithPluginFS(this, panel))
        SalamanderGeneral->SetUserWorkedOnPanelPath(panel);
    item.AddRef(); // (a message shown on the way may refresh the panel)
    WpdOpenFile(SalamanderGeneral->GetMainWindowHWND(), sel, DisplayDir());
    item.Release();
}
